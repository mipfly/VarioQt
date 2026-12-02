#ifndef ST7306DISPLAYRECOVERY_H
#define ST7306DISPLAYRECOVERY_H

#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>

#include "St7306FramePacking.h"
#include "St7306FrameSync.h"

/* Error handling and recovery of the ST7306 driver (Threads/Fb2SPIThread).
   Free of spidev, gpiod, framebuffer and Qt, so the production transaction,
   frame transfer and recovery logic can be run on the host against
   simulated I/O.

   - Transaction: the first failure of a command/data sequence is recorded
     and every later bus operation of the same transaction is skipped, so a
     failed transfer never continues as if it had succeeded.
   - writeCommand / sendFrame: the panel byte sequences, over a Bus.
   - DisplayStatus: thread-safe availability state and last failure.
   - RecoveryTracker / runDisplaySession: bounded, interruptible bring-up
     and recovery around the frame loop. */
namespace St7306 {

// ── Errors and transactions ───────────────────────────────────────────────

enum class IoOp {
    None,
    SpiOpen, SpiConfig, SpiCommand, SpiData, SpiFrameChunk,
    GpioChip, GpioLine, GpioRequest, GpioSet,
    FbOpen, FbIoctl, FbGeometry, FbMap, ShadowAlloc, Lut
};

inline const char *ioOpName(IoOp op)
{
    switch (op) {
    case IoOp::None: return "none";
    case IoOp::SpiOpen: return "SPI open";
    case IoOp::SpiConfig: return "SPI configuration";
    case IoOp::SpiCommand: return "SPI command";
    case IoOp::SpiData: return "SPI command data";
    case IoOp::SpiFrameChunk: return "SPI frame chunk";
    case IoOp::GpioChip: return "GPIO chip open";
    case IoOp::GpioLine: return "GPIO line lookup";
    case IoOp::GpioRequest: return "GPIO line request";
    case IoOp::GpioSet: return "GPIO set";
    case IoOp::FbOpen: return "framebuffer open";
    case IoOp::FbIoctl: return "framebuffer ioctl";
    case IoOp::FbGeometry: return "framebuffer geometry";
    case IoOp::FbMap: return "framebuffer mmap";
    case IoOp::ShadowAlloc: return "shadow allocation";
    case IoOp::Lut: return "lookup table";
    }
    return "unknown";
}

/* One failure: the operation, errno (EIO for a short transfer), a detail
   (command byte, frame chunk index, GPIO number, ioctl step) and, for
   transfers, the bytes requested and actually moved. */
struct IoError {
    IoOp op = IoOp::None;
    int err = 0;
    int detail = -1;
    long expected = -1;
    long actual = -1;
    bool valid() const { return op != IoOp::None; }
};

inline std::string describe(const IoError &e)
{
    if (!e.valid())
        return "no error";
    char buf[200];
    int n = std::snprintf(buf, sizeof buf, "%s failed (errno %d: %s", ioOpName(e.op), e.err, std::strerror(e.err));
    if (n > 0 && size_t(n) < sizeof buf && e.detail >= 0)
        n += std::snprintf(buf + n, sizeof buf - size_t(n), ", detail %d", e.detail);
    if (n > 0 && size_t(n) < sizeof buf && e.expected >= 0)
        n += std::snprintf(buf + n, sizeof buf - size_t(n), ", %ld of %ld bytes", e.actual, e.expected);
    if (n > 0 && size_t(n) < sizeof buf)
        std::snprintf(buf + n, sizeof buf - size_t(n), ")");
    return buf;
}

// Sticky first error of one command/frame sequence (display thread only).
class Transaction {
public:
    bool ok() const { return !mError.valid(); }
    const IoError &error() const { return mError; }
    void reset() { mError = IoError(); }
    void fail(IoOp op, int err, int detail, long expected = -1, long actual = -1)
    {
        if (!ok())
            return;
        mError.op = op;
        mError.err = err ? err : EIO;
        mError.detail = detail;
        mError.expected = expected;
        mError.actual = actual;
    }

private:
    IoError mError;
};

// ── Panel byte sequences over a Bus ───────────────────────────────────────
/* Bus: int setLine(PanelLine, int level) returns 0 or -errno;
        long write(const uint8_t *, size_t) returns the bytes moved or -errno
        (one spidev SPI_IOC_MESSAGE(1)). */
enum class PanelLine { Dc, Rst };

static const uint8_t CmdCaset = 0x2A;
static const uint8_t CmdRaset = 0x2B;
static const uint8_t CmdRamwr = 0x2C;

template <typename Bus>
inline bool setLine(Bus &bus, Transaction &tx, PanelLine line, int level, int gpio)
{
    if (!tx.ok())
        return false;
    const int r = bus.setLine(line, level);
    if (r < 0) {
        tx.fail(IoOp::GpioSet, -r, gpio);
        return false;
    }
    return true;
}

// A complete write: anything else (error or short transfer) fails the transaction.
template <typename Bus>
inline bool writeBytes(Bus &bus, Transaction &tx, IoOp op, int detail, const uint8_t *data, size_t size)
{
    if (!tx.ok())
        return false;
    const long r = bus.write(data, size);
    if (r < 0) {
        tx.fail(op, int(-r), detail, long(size), 0);
        return false;
    }
    if (size_t(r) != size) {
        tx.fail(op, EIO, detail, long(size), r);
        return false;
    }
    return true;
}

// Command byte with DC low, then its parameters (if any) with DC high.
template <typename Bus>
inline bool writeCommand(Bus &bus, Transaction &tx, int dcGpio, uint8_t cmd, const uint8_t *data, int len)
{
    if (!setLine(bus, tx, PanelLine::Dc, 0, dcGpio) || !writeBytes(bus, tx, IoOp::SpiCommand, cmd, &cmd, 1))
        return false;
    if (len > 0 && data != nullptr)
        return setLine(bus, tx, PanelLine::Dc, 1, dcGpio) && writeBytes(bus, tx, IoOp::SpiData, cmd, data, size_t(len));
    return true;
}

/* One frame: RAM window (CASET, RASET), RAMWR, then the packed frame in
   t.chunks chunks of t.chunkBytes with DC high. Stops at the first failure;
   the next frame starts again from CASET, so a complete frame replaces a
   partial one. */
template <typename Bus>
inline bool sendFrame(Bus &bus, Transaction &tx, int dcGpio, const Transfer &t, const uint8_t *frame)
{
    const uint8_t caset[] = {t.columnStart, uint8_t(t.columnStart + t.columnCount - 1)};
    const uint8_t raset[] = {t.rowStart, uint8_t(t.rowStart + t.rowCount - 1)};
    if (!writeCommand(bus, tx, dcGpio, CmdCaset, caset, 2) || !writeCommand(bus, tx, dcGpio, CmdRaset, raset, 2) ||
        !writeCommand(bus, tx, dcGpio, CmdRamwr, nullptr, 0) || !setLine(bus, tx, PanelLine::Dc, 1, dcGpio))
        return false;
    for (int chunk = 0; chunk < t.chunks; ++chunk)
        if (!writeBytes(bus, tx, IoOp::SpiFrameChunk, chunk, frame + size_t(chunk) * size_t(t.chunkBytes), size_t(t.chunkBytes)))
            return false;
    return true;
}

// ── Availability ──────────────────────────────────────────────────────────

enum class DisplayState { Initializing, Operational, Recovering, Unavailable, Stopping };

inline const char *displayStateName(DisplayState s)
{
    switch (s) {
    case DisplayState::Initializing: return "initializing";
    case DisplayState::Operational: return "operational";
    case DisplayState::Recovering: return "recovering";
    case DisplayState::Unavailable: return "unavailable";
    case DisplayState::Stopping: return "stopping";
    }
    return "unknown";
}

/* Written by the display thread (state, failures) and by stop() (Stopping);
   read by any thread. Stopping is final. */
class DisplayStatus {
public:
    DisplayState state() const { return DisplayState(mState.load()); }

    // Returns false if the state was not changed (already s, or Stopping).
    bool set(DisplayState s)
    {
        int cur = mState.load();
        do {
            if (cur == int(DisplayState::Stopping) || cur == int(s))
                return false;
        } while (!mState.compare_exchange_weak(cur, int(s)));
        return true;
    }

    void setStopping() { mState.store(int(DisplayState::Stopping)); }

    void recordFailure(const IoError &e)
    {
        std::lock_guard<std::mutex> lk(mMutex);
        mLast = e;
        ++mFailures;
    }
    IoError lastFailure() const
    {
        std::lock_guard<std::mutex> lk(mMutex);
        return mLast;
    }
    uint32_t failureCount() const
    {
        std::lock_guard<std::mutex> lk(mMutex);
        return mFailures;
    }

private:
    std::atomic<int> mState{int(DisplayState::Initializing)};
    mutable std::mutex mMutex;
    IoError mLast;
    uint32_t mFailures = 0;
};

// ── Recovery policy ───────────────────────────────────────────────────────

/* Defaults (conservative):
   - a frame whose transfer fails is abandoned and the complete frame is
     sent again at the next tick (<= 100 ms); 3 consecutive failed frames
     are a persistent failure;
   - a persistent failure releases SPI and GPIO, waits, re-acquires them and
     resets and re-initialises the panel with the same profile, then sends
     the complete current frame;
   - waits before bring-up attempts: 1, 2, 5, 10, 30 s (the very first
     start-up attempt does not wait); every attempt counts, successful or
     not, until the display has stayed operational for 60 s, so a display
     that keeps failing is reset at most 5 times before it is declared
     unavailable (no further hardware access until VarioQt restarts);
   - every wait ends early on stop(). */
struct RecoveryLimits {
    int frameFailuresBeforeRecovery = 3;
    int maxAttempts = 5;
    int64_t stableMs = 60000;
    int64_t backoffMs[5] = {1000, 2000, 5000, 10000, 30000};
};

class RecoveryTracker {
public:
    explicit RecoveryTracker(const RecoveryLimits &limits) : mLimits(limits) {}

    void frameSucceeded() { mFrameFailures = 0; }
    // True when the failure is persistent (recovery needed).
    bool frameFailed() { return ++mFrameFailures >= mLimits.frameFailuresBeforeRecovery; }

    void beginEpisode(int64_t nowMs)
    {
        if (mOperationalSince >= 0 && nowMs - mOperationalSince >= mLimits.stableMs)
            mAttempts = 0;
        mFrameFailures = 0;
    }
    bool attemptAllowed() const { return mAttempts < mLimits.maxAttempts; }
    int64_t delayBeforeAttempt(bool firstStartupAttempt) const
    {
        if (firstStartupAttempt && mAttempts == 0)
            return 0;
        const int n = int(sizeof(mLimits.backoffMs) / sizeof(mLimits.backoffMs[0]));
        return mLimits.backoffMs[mAttempts < n ? mAttempts : n - 1];
    }
    void attemptStarted() { ++mAttempts; }
    int consecutiveFrameFailures() const { return mFrameFailures; }
    void attemptSucceeded(int64_t nowMs) { mOperationalSince = nowMs; mFrameFailures = 0; }
    int attempts() const { return mAttempts; }

private:
    RecoveryLimits mLimits;
    int mFrameFailures = 0;
    int mAttempts = 0;
    int64_t mOperationalSince = -1;
};

/* Outcome of one frame cycle (hw.frame): Sent = a complete frame transaction
   succeeded; Suppressed = no transaction was made because the packed frame
   equals what the panel already shows (St7306FrameSuppression.h) - neither a
   success nor a failure, so it leaves the failure streak and the recovery
   state untouched; Failed = a transaction failed or was short. A hardware
   object whose frame() returns bool keeps working: true is Sent. */
enum class FrameResult { Sent, Suppressed, Failed };

inline FrameResult toFrameResult(FrameResult r) { return r; }
inline FrameResult toFrameResult(bool sent) { return sent ? FrameResult::Sent : FrameResult::Failed; }

/* Observer of the session for the optional diagnostics
   (St7306DisplayStats.h); it only records, the session's decisions do not
   depend on it. NullSessionObserver is the default. */
struct NullSessionObserver {
    void stateChanged(DisplayState, DisplayState) {}
    void beforeAttempt() {}
    void afterAttempt(bool /*recovering*/, bool /*ok*/) {}
    void failure(const IoError &) {}
    void frameFailure(int /*consecutive*/) {}
    void frameSucceeded() {}
};

/* The production display session, run by the display thread after the
   framebuffer is set up. Hw (display-thread object):
       bool acquire();     SPI device and configuration, DC/RST (TE optional)
       bool initPanel();   hardware reset and the panel's init sequence
       void release();     everything acquire() took; idempotent
       FrameResult or bool frame(const FrameState &);
                           capture, pack, then send or suppress one frame
       IoError error() const;           failure of the last call
   report(bool warning, const std::string &) is rate-limited by the caller's
   reporter; nowMs() is a monotonic clock. Returns on stop or when the
   display is declared unavailable; all panel resources are released. */
template <typename Hw, typename Clock, typename Report, typename Observer>
inline void runDisplaySession(Hw &hw, FrameSync &sync, DisplayStatus &status, const RecoveryLimits &limits,
                              std::chrono::milliseconds period, Clock nowMs, Report report, Observer &observer)
{
    RecoveryTracker tracker(limits);
    EventThrottle frameErrors(60000);

    auto setState = [&](DisplayState to) -> bool {
        const DisplayState from = status.state();
        if (!status.set(to))
            return false;
        observer.stateChanged(from, to);
        return true;
    };
    auto recordFailure = [&](const IoError &e) {
        status.recordFailure(e);
        observer.failure(e);
    };

    auto bringUp = [&](bool startup) -> bool {
        tracker.beginEpisode(nowMs());
        if (!startup && setState(DisplayState::Recovering))
            report(true, "ST7306: display recovering after: " + describe(status.lastFailure()));
        bool first = true;
        for (;;) {
            if (sync.stopRequested())
                return false;
            if (!tracker.attemptAllowed()) {
                if (setState(DisplayState::Unavailable))
                    report(true, "ST7306: display unavailable after " + std::to_string(tracker.attempts()) +
                                 " bring-up attempts; last failure: " + describe(status.lastFailure()) +
                                 ". Display output stopped until VarioQt restarts; other functions continue.");
                return false;
            }
            const int64_t delay = tracker.delayBeforeAttempt(startup && first);
            first = false;
            if (delay > 0 && sync.waitForStop(std::chrono::milliseconds(delay)))
                return false;
            tracker.attemptStarted();
            observer.beforeAttempt();
            const bool ok = hw.acquire() && hw.initPanel();
            observer.afterAttempt(!startup, ok);
            if (ok) {
                tracker.attemptSucceeded(nowMs());
                if (setState(DisplayState::Operational))
                    report(false, startup ? std::string("ST7306: display operational")
                                          : "ST7306: display recovered (attempt " + std::to_string(tracker.attempts()) + ")");
                return true;
            }
            const IoError e = hw.error();
            recordFailure(e);
            hw.release();
            report(true, "ST7306: display bring-up attempt " + std::to_string(tracker.attempts()) + " failed: " + describe(e));
        }
    };

    if (bringUp(true)) {
        runFrameLoopUntil(sync, period, [&](const FrameState &state) -> bool {
            const FrameResult result = toFrameResult(hw.frame(state));
            if (result == FrameResult::Suppressed)
                return true;                 // nothing was sent: no success, no failure, no state change
            if (result == FrameResult::Sent) {
                tracker.frameSucceeded();
                observer.frameSucceeded();
                return true;
            }
            const IoError e = hw.error();
            recordFailure(e);
            if (const uint32_t n = frameErrors.note(nowMs()))
                report(true, "ST7306: frame transfer abandoned (" + std::to_string(n) + " since last report): " + describe(e));
            const bool persistent = tracker.frameFailed();
            observer.frameFailure(tracker.consecutiveFrameFailures());
            if (!persistent)
                return true;                 // isolated: complete frame again at the next tick
            hw.release();
            if (!bringUp(false))
                return false;                // stop, or unavailable
            // Restore the complete current frame at once (the reference is
            // invalid after a bring-up, so this is never suppressed).
            const FrameResult restored = toFrameResult(hw.frame(sync.state()));
            if (restored == FrameResult::Sent) {
                tracker.frameSucceeded();
                observer.frameSucceeded();
            } else if (restored == FrameResult::Failed) {
                recordFailure(hw.error());
                tracker.frameFailed();
                observer.frameFailure(tracker.consecutiveFrameFailures());
            }
            return true;
        });
    }
    hw.release();
}

template <typename Hw, typename Clock, typename Report>
inline void runDisplaySession(Hw &hw, FrameSync &sync, DisplayStatus &status, const RecoveryLimits &limits,
                              std::chrono::milliseconds period, Clock nowMs, Report report)
{
    NullSessionObserver none;
    runDisplaySession(hw, sync, status, limits, period, nowMs, report, none);
}

} // namespace St7306

#endif // ST7306DISPLAYRECOVERY_H
