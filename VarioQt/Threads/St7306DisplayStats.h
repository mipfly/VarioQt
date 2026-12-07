#ifndef ST7306DISPLAYSTATS_H
#define ST7306DISPLAYSTATS_H

#include <atomic>
#include <cerrno>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include <fcntl.h>
#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif
#include <pthread.h>
#include <sched.h>
#include <unistd.h>

#include "St7306DisplayRecovery.h"
#include "St7306FramePacking.h"
#include "St7306FrameReference.h"

/* Optional runtime instrumentation of the ST7306 driver
   (Display/Diagnostics=1, Threads/Fb2SPIThread). Free of Qt, spidev, gpiod
   and the framebuffer, so the production measurement, formatting and
   publication code runs on the host with simulated clocks and I/O.

   - DisplayInstrument: display thread only. Fixed-size counters and timing
     histograms, cumulative and per interval. The exact comparison of each
     packed frame with the last one transmitted successfully is made by the
     driver (St7306FrameReference.h), not here, so there is no second copy of
     the previous frame; the instrument only counts its decisions. No
     allocation, lock, system call or output per frame: the caller passes the
     monotonic times it measured.
   - StatsPublisher: a separate, non-real-time thread owning the output. The
     display thread hands it a snapshot once per interval through a single
     slot (try_lock, never blocks; a newer snapshot replaces an unwritten
     one), and it writes compact JSON to /tmp/onex-display-stats atomically
     (temporary file + rename). No queue, no Qt logging, no Bluetooth.

   Nothing here exists unless diagnostics are enabled. */
namespace St7306 {

// ── Statistics ────────────────────────────────────────────────────────────

// Histogram bin upper bounds in microseconds; the last bin is open (> 250 ms).
static const uint32_t HistBoundsUs[] = {100, 250, 500, 1000, 2500, 5000, 10000, 25000, 50000, 100000, 250000};
static const int HistBins = int(sizeof(HistBoundsUs) / sizeof(HistBoundsUs[0])) + 1;

struct TimingStat {
    uint64_t count = 0;
    uint64_t sumUs = 0;
    uint64_t minUs = 0;
    uint64_t maxUs = 0;
    uint32_t bins[HistBins] = {};

    void add(uint64_t us)
    {
        minUs = count == 0 || us < minUs ? us : minUs;
        maxUs = us > maxUs ? us : maxUs;
        ++count;
        sumUs += us;
        int b = 0;
        while (b < HistBins - 1 && us > HistBoundsUs[b])
            ++b;
        ++bins[b];
    }
    void merge(const TimingStat &o)
    {
        if (o.count == 0)
            return;
        minUs = count == 0 || o.minUs < minUs ? o.minUs : minUs;
        maxUs = o.maxUs > maxUs ? o.maxUs : maxUs;
        count += o.count;
        sumUs += o.sumUs;
        for (int i = 0; i < HistBins; ++i)
            bins[i] += o.bins[i];
    }
    double meanUs() const { return count ? double(sumUs) / double(count) : 0.0; }
    /* Estimated percentile: the upper bound of the bin holding it, capped at
       the observed maximum (exact max for the open bin). */
    uint64_t percentileUs(double p) const
    {
        if (count == 0)
            return 0;
        const uint64_t rank = uint64_t(p * double(count) + 0.999999);
        uint64_t seen = 0;
        for (int b = 0; b < HistBins; ++b) {
            seen += bins[b];
            if (seen >= (rank ? rank : 1)) {
                const uint64_t upper = b < HistBins - 1 ? HistBoundsUs[b] : maxUs;
                return upper < maxUs ? upper : maxUs;
            }
        }
        return maxUs;
    }
};

enum TimingId {
    TimShadowCopy,     // source capture/comparison into compact shadow; every prepared frame
    TimLutRebuild,     // lookup table rebuild (orientation change)
    TimPack,           // actual packing executions only; no samples for cache hits
    TimTeWait,         // waiting for the TE edge (or its timeout); transmitted frames only
    TimSpiFrame,       // CASET/RASET/RAMWR and the frame chunks; transmitted frames only
    TimFrameTotal,     // whole frame, start to end of the send; transmitted frames only (a suppressed cycle has no send)
    TimRecoveryInit,   // one bring-up attempt: acquire + reset + init
    TimBetweenFrames,  // between consecutive successful transmissions
    TimingCount
};

inline const char *timingName(int t)
{
    static const char *const names[TimingCount] = {"shadow_copy", "lut_rebuild", "pack", "te_wait", "spi_frame",
                                                   "frame_total", "recovery_init", "between_frames"};
    return t >= 0 && t < TimingCount ? names[t] : "unknown";
}

enum CounterId {
    CntFramesPrepared,       // frame cycles with a prepared payload (capture + executed or cached packing)
    CntSendAttempts,         // frame transmissions started
    CntSendOk,               // frames whose every SPI transfer completed (not: shown on the LCD)
    CntSendFailed,           // frames abandoned at a failed or short transfer
    CntIdentical,            // prepared frames equal (memcmp) to the last frame sent successfully
    CntChanged,              // prepared frames differing from it, or with none sent yet
    CntLutRebuilds,          // successful rebuilds after an orientation change
    CntLutRejected,          // orientations the framebuffer cannot serve
    CntTeTimeouts,           // TE waits that ended without an edge (incl. no TE line)
    CntSpiErrors,            // SPI transfers that failed (errno)
    CntSpiShort,             // SPI transfers that moved fewer bytes than requested
    CntGpioErrors,           // GPIO acquisition or line-change failures
    CntFbFailures,           // framebuffer setup failures
    CntSpiBytesRequested,    // bytes handed to SPI_IOC_MESSAGE (commands, data, frames)
    CntSpiBytesTransferred,  // bytes the kernel reported as transferred
    CntFrameBytesSent,       // packed frame bytes of successful frames
    CntFrameTxBytes,         // bytes transferred inside frame transactions (CASET..last chunk)
    CntStartupAttempts,      // bring-up attempts while initializing
    CntRecoveryAttempts,     // bring-up attempts while recovering
    CntRecoveries,           // recovering -> operational
    CntFailedRecoveries,     // recovering -> unavailable
    CntBringupFailures,      // failed bring-up attempts (any)
    CntFrameFailures,        // frame failures seen by the recovery session
    CntUpdateRequests,       // forceUpdate() / orientation changes (FrameSync)
    CntCoalescedRequests,    // requests made while one was still pending
    CntRequestWakeups,       // frame loop woken by a request
    CntPeriodicWakeups,      // frame loop woken by the 100 ms period
    CntOrientationChanges,
    CntThemeChanges,
    CntFramesSuppressed,     // M2: prepared frames not transmitted (decision): exactly equal to what the panel shows, forced-refresh interval not elapsed
    CntForcedRefreshes,      // M2: transmissions attempted only because the forced-refresh interval elapsed on an otherwise suppressible frame (attempt; outcome in send_ok / send_failed)
    CntSourceCompared,       // source captures with a valid preceding compact snapshot
    CntSourceUnchanged,      // exact byte equality of the captured source with that snapshot
    CntPackingExecutions,    // existing packer ran, including invalidated contexts and failed sends
    CntPackingSkips,         // valid packed cache reused, including suppressions or forced/full sends
    CounterCount
};

inline const char *counterName(int c)
{
    static const char *const names[CounterCount] = {
        "frames_prepared", "send_attempts", "send_ok", "send_failed", "identical_frames", "changed_frames",
        "lut_rebuilds", "lut_rejected", "te_timeouts", "spi_errors", "spi_short_transfers", "gpio_errors",
        "fb_failures", "spi_bytes_requested", "spi_bytes_transferred", "frame_bytes_sent", "frame_tx_bytes", "startup_attempts",
        "recovery_attempts", "recoveries", "failed_recoveries", "bringup_failures", "frame_failures",
        "update_requests", "coalesced_requests", "request_wakeups", "periodic_wakeups", "orientation_changes",
        "theme_changes", "frames_suppressed", "forced_refreshes",
        "source_compared", "source_unchanged", "packing_executions", "packing_skips"};
    return c >= 0 && c < CounterCount ? names[c] : "unknown";
}

struct StatsBlock {
    uint64_t counters[CounterCount] = {};
    TimingStat timings[TimingCount];
    uint64_t durationUs = 0;     // wall time covered
    uint64_t cpuNs = 0;          // display thread CPU time in it
    uint64_t recoveringUs = 0;   // time spent in the recovering state

    void merge(const StatsBlock &o)
    {
        for (int i = 0; i < CounterCount; ++i)
            counters[i] += o.counters[i];
        for (int i = 0; i < TimingCount; ++i)
            timings[i].merge(o.timings[i]);
        durationUs += o.durationUs;
        cpuNs += o.cpuNs;
        recoveringUs += o.recoveringUs;
    }
};

// Static description of the driver, filled once by the display thread.
struct StatsHeader {
    bool rbw = false;
    int pid = 0;
    int displayTid = 0;
    int64_t processStartMs = 0;    // CLOCK_MONOTONIC at run() start
    uint64_t processStartTicks = 0; // /proc/self/stat field 22 (clock ticks since boot)
    int intervalS = 60;
    int forcedRefreshMs = int(ForcedRefreshUs / 1000);   // M2: internal forced full-refresh interval
    uint32_t fbXres = 0, fbYres = 0, fbXresVirtual = 0, fbYresVirtual = 0, fbLineLength = 0, fbBpp = 0;
    uint64_t fbMapBytes = 0;
    uint32_t spiRequestedHz = 0;
    int spiMode = 0, spiBits = 0;
    Transfer transfer = transferFor(false);
};

struct Snapshot {
    StatsHeader header;
    uint64_t sequence = 0;
    int64_t monotonicMs = 0;      // CLOCK_MONOTONIC when taken
    int64_t boottimeMs = 0;       // CLOCK_BOOTTIME when taken (comparable with /proc/uptime)
    const char *reason = "interval";
    bool final = false;
    DisplayState state = DisplayState::Initializing;
    bool landscape = false;
    bool darkTheme = false;
    int consecutiveFrameFailures = 0;
    int maxConsecutiveFrameFailures = 0;
    IoError lastError;
    StatsBlock interval;
    StatsBlock cumulative;
};

// Counters kept by FrameSync (any thread), read once per interval.
struct RequestCounters {
    uint64_t requests = 0, coalesced = 0, requestWakeups = 0, periodicWakeups = 0, orientationChanges = 0, themeChanges = 0;
};

/* Display-thread measurements. The caller measures times (monotonic, µs)
   only when diagnostics are enabled; nothing here reads a clock. */
class DisplayInstrument {
public:
    DisplayInstrument(const StatsHeader &header, int64_t startUs) : mHeader(header), mIntervalStartUs(startUs)
    {
        mNextDueUs = startUs + int64_t(header.intervalS) * 1000000;
    }

    StatsHeader &header() { return mHeader; }
    void count(CounterId c, uint64_t n = 1) { mInterval.counters[c] += n; }
    void time(TimingId t, uint64_t us) { mInterval.timings[t].add(us); }

    void lutRebuilt(uint64_t us, bool ok)
    {
        if (ok) {
            count(CntLutRebuilds);
            time(TimLutRebuild, us);
        } else {
            count(CntLutRejected);
        }
    }

    /* A frame payload was prepared (packed or cached), and the driver decided (St7306FrameReference.h).
       identical: exactly equal to the last frame transmitted successfully;
       suppressed: it will not be transmitted; forced: it will be transmitted
       only because the forced-refresh interval elapsed. Every prepared frame
       is either suppressed or a send attempt:
       frames_prepared = frames_suppressed + send_attempts, and
       send_attempts = send_ok + send_failed (a failed frame is abandoned and
       counted as failed; the next one is sent complete). */
    void framePrepared(const FrameDecision &d, bool sourceCompared = false, bool sourceUnchanged = false,
                       bool packingExecuted = true)
    {
        count(CntFramesPrepared);
        if (sourceCompared) count(CntSourceCompared);
        if (sourceUnchanged) count(CntSourceUnchanged);
        count(packingExecuted ? CntPackingExecutions : CntPackingSkips);
        count(d.identical ? CntIdentical : CntChanged);
        if (d.action == FrameAction::Suppress)
            count(CntFramesSuppressed);
        else if (d.action == FrameAction::SendForced)
            count(CntForcedRefreshes);
    }
    // A transmission was attempted (never called for a suppressed frame).
    void frameSent(bool ok, size_t bytes, uint64_t sendUs, uint64_t frameUs, int64_t nowUs)
    {
        count(CntSendAttempts);
        time(TimSpiFrame, sendUs);
        time(TimFrameTotal, frameUs);
        if (!ok) {
            count(CntSendFailed);
            return;
        }
        count(CntSendOk);
        count(CntFrameBytesSent, bytes);
        if (mLastOkUs >= 0)
            time(TimBetweenFrames, uint64_t(nowUs - mLastOkUs));
        mLastOkUs = nowUs;
    }
    // Frame transactions (CASET .. last chunk), for the frame throughput.
    void beginFrameTx() { mInFrameTx = true; }
    void endFrameTx() { mInFrameTx = false; }

    void spiWrite(size_t requested, long result)
    {
        count(CntSpiBytesRequested, requested);
        if (result < 0) {
            count(CntSpiErrors);
            return;
        }
        count(CntSpiBytesTransferred, uint64_t(result));
        if (mInFrameTx)
            count(CntFrameTxBytes, uint64_t(result));
        if (size_t(result) != requested)
            count(CntSpiShort);
    }

    // A failure seen by the driver (acquisition, init, frame, framebuffer).
    void failure(const IoError &e)
    {
        mLastError = e;
        switch (e.op) {
        case IoOp::GpioChip: case IoOp::GpioLine: case IoOp::GpioRequest: case IoOp::GpioSet:
            count(CntGpioErrors);
            break;
        case IoOp::FbOpen: case IoOp::FbIoctl: case IoOp::FbGeometry: case IoOp::FbMap:
        case IoOp::ShadowAlloc: case IoOp::Lut:
            count(CntFbFailures);
            break;
        default:
            break;
        }
    }

    void bringUpAttempt(bool recovering, bool ok, uint64_t us)
    {
        count(recovering ? CntRecoveryAttempts : CntStartupAttempts);
        time(TimRecoveryInit, us);
        if (!ok)
            count(CntBringupFailures);
    }

    void frameFailure(int consecutive)
    {
        count(CntFrameFailures);
        mConsecutive = consecutive;
        mMaxConsecutive = consecutive > mMaxConsecutive ? consecutive : mMaxConsecutive;
    }
    void frameSucceeded() { mConsecutive = 0; }

    void stateChanged(DisplayState from, DisplayState to, int64_t nowUs)
    {
        if (to == DisplayState::Recovering && mRecoveringSinceUs < 0)
            mRecoveringSinceUs = nowUs;
        if (from == DisplayState::Recovering && to != DisplayState::Recovering) {
            closeRecovering(nowUs);
            if (to == DisplayState::Operational)
                count(CntRecoveries);
            else if (to == DisplayState::Unavailable)
                count(CntFailedRecoveries);
        }
    }

    bool due(int64_t nowUs) const { return nowUs >= mNextDueUs; }

    /* Closes the interval: fills `out` with the interval and cumulative
       statistics and starts a new interval. cpuNs: display thread CPU time
       (CLOCK_THREAD_CPUTIME_ID) now. */
    void takeSnapshot(Snapshot &out, int64_t nowUs, int64_t monotonicMs, uint64_t cpuNs, const RequestCounters &rc,
                      DisplayState state, const FrameState &fs, const char *reason, bool final, int64_t boottimeMs = 0)
    {
        closeRecovering(nowUs);
        if (state == DisplayState::Recovering)
            mRecoveringSinceUs = nowUs;
        mInterval.durationUs = uint64_t(nowUs - mIntervalStartUs);
        mInterval.cpuNs = cpuNs >= mLastCpuNs ? cpuNs - mLastCpuNs : 0;
        mInterval.counters[CntUpdateRequests] = rc.requests - mLastRequests.requests;
        mInterval.counters[CntCoalescedRequests] = rc.coalesced - mLastRequests.coalesced;
        mInterval.counters[CntRequestWakeups] = rc.requestWakeups - mLastRequests.requestWakeups;
        mInterval.counters[CntPeriodicWakeups] = rc.periodicWakeups - mLastRequests.periodicWakeups;
        mInterval.counters[CntOrientationChanges] = rc.orientationChanges - mLastRequests.orientationChanges;
        mInterval.counters[CntThemeChanges] = rc.themeChanges - mLastRequests.themeChanges;
        mCumulative.merge(mInterval);

        out.header = mHeader;
        out.sequence = ++mSequence;
        out.monotonicMs = monotonicMs;
        out.boottimeMs = boottimeMs;
        out.reason = reason;
        out.final = final;
        out.state = state;
        out.landscape = fs.landscape;
        out.darkTheme = fs.darkTheme;
        out.consecutiveFrameFailures = mConsecutive;
        out.maxConsecutiveFrameFailures = mMaxConsecutive;
        out.lastError = mLastError;
        out.interval = mInterval;
        out.cumulative = mCumulative;

        mInterval = StatsBlock();
        mIntervalStartUs = nowUs;
        mLastCpuNs = cpuNs;
        mLastRequests = rc;
        mNextDueUs = nowUs + int64_t(mHeader.intervalS) * 1000000;
    }


private:
    void closeRecovering(int64_t nowUs)
    {
        if (mRecoveringSinceUs >= 0) {
            mInterval.recoveringUs += uint64_t(nowUs - mRecoveringSinceUs);
            mRecoveringSinceUs = -1;
        }
    }

    StatsHeader mHeader;
    StatsBlock mInterval;
    StatsBlock mCumulative;
    int64_t mIntervalStartUs;
    int64_t mNextDueUs;
    int64_t mLastOkUs = -1;
    int64_t mRecoveringSinceUs = -1;
    uint64_t mLastCpuNs = 0;
    uint64_t mSequence = 0;
    RequestCounters mLastRequests;
    int mConsecutive = 0;
    int mMaxConsecutive = 0;
    IoError mLastError;
    bool mInFrameTx = false;
};

// ── JSON ──────────────────────────────────────────────────────────────────

class JsonOut {
public:
    JsonOut(char *buf, size_t size) : mBuf(buf), mSize(size) { if (size) buf[0] = 0; }
    void raw(const char *s) { printf("%s", s); }
    template <typename... A>
    void printf(const char *fmt, A... a)
    {
        if (mLen >= mSize)
            return;
        const int n = std::snprintf(mBuf + mLen, mSize - mLen, fmt, a...);
        if (n < 0 || size_t(n) >= mSize - mLen) { mLen = mSize; mOverflow = true; return; }
        mLen += size_t(n);
    }
    size_t length() const { return mOverflow ? 0 : mLen; }
    bool overflow() const { return mOverflow; }

private:
    char *mBuf;
    size_t mSize;
    size_t mLen = 0;
    bool mOverflow = false;
};

inline void jsonBlock(JsonOut &j, const StatsBlock &b)
{
    j.raw("{\"counters\":{");
    for (int c = 0; c < CounterCount; ++c)
        j.printf("%s\"%s\":%llu", c ? "," : "", counterName(c), (unsigned long long)b.counters[c]);
    j.raw("},\"timing_us\":{");
    for (int t = 0; t < TimingCount; ++t) {
        const TimingStat &s = b.timings[t];
        j.printf("%s\"%s\":{\"count\":%llu,\"min\":%llu,\"max\":%llu,\"mean\":%.1f,\"sum\":%llu,\"p50_le\":%llu,\"p95_le\":%llu,\"hist\":[",
                 t ? "," : "", timingName(t), (unsigned long long)s.count, (unsigned long long)s.minUs,
                 (unsigned long long)s.maxUs, s.meanUs(), (unsigned long long)s.sumUs,
                 (unsigned long long)s.percentileUs(0.50), (unsigned long long)s.percentileUs(0.95));
        for (int i = 0; i < HistBins; ++i)
            j.printf("%s%u", i ? "," : "", s.bins[i]);
        j.raw("]}");
    }
    const double seconds = double(b.durationUs) / 1e6;
    const TimingStat &spi = b.timings[TimSpiFrame];
    j.printf("},\"duration_ms\":%.1f,\"cpu_ms\":%.1f,\"cpu_utilization\":%.4f,\"recovering_ms\":%.1f,"
             "\"frames_per_s\":%.2f,\"prepared_per_s\":%.2f,\"transmitted_per_s\":%.2f,\"spi_bytes_per_s\":%.0f,\"spi_bytes_per_s_while_sending\":%.0f,\"te_wait_share\":%.4f}",
             double(b.durationUs) / 1000.0, double(b.cpuNs) / 1e6,
             b.durationUs ? double(b.cpuNs) / 1000.0 / double(b.durationUs) : 0.0, double(b.recoveringUs) / 1000.0,
             seconds > 0 ? double(b.counters[CntSendOk]) / seconds : 0.0,
             seconds > 0 ? double(b.counters[CntFramesPrepared]) / seconds : 0.0,
             seconds > 0 ? double(b.counters[CntSendOk]) / seconds : 0.0,
             seconds > 0 ? double(b.counters[CntSpiBytesTransferred]) / seconds : 0.0,
             spi.sumUs ? double(b.counters[CntFrameTxBytes]) * 1e6 / double(spi.sumUs) : 0.0,
             b.durationUs ? double(b.timings[TimTeWait].sumUs) / double(b.durationUs) : 0.0);
}

/* Schema "onex-display-stats/4" (3 = 2 plus the M2 counters frames_suppressed
   and forced_refreshes, prepared_per_s / transmitted_per_s (frames_per_s is
   the transmitted rate, as before) and forced_refresh_ms; te_wait, spi_frame
   and frame_total now cover transmitted frames only. 2: frame_tx_bytes,
   boottime_ms, process_start_ticks; spi_bytes_per_s_while_sending counts
   frame transactions only. A v2 consumer reading counters by name keeps
   working; v2 snapshots have no M2 counters). Returns the length, or 0 if `size` is too small.
   A snapshot belongs to the running VarioQt only if boot_id is the running
   boot and /proc/<pid>/stat field 22 equals process_start_ticks (PID reuse
   and restarts change it). It is fresh if /proc/uptime - boottime_ms is at
   most 2 x interval_s, or if it is final (the display thread has ended and
   publishes nothing more). */
inline size_t formatSnapshotJson(const Snapshot &s, const char *bootId, uint64_t droppedOffers, uint64_t writeErrors,
                                 char *buf, size_t size)
{
    const StatsHeader &h = s.header;
    JsonOut j(buf, size);
    j.printf("{\"schema\":\"onex-display-stats/4\",\"sequence\":%llu,\"reason\":\"%s\",\"final\":%s,"
             "\"pid\":%d,\"display_tid\":%d,\"process_start_ticks\":%llu,\"boot_id\":\"%s\",\"monotonic_ms\":%lld,"
             "\"boottime_ms\":%lld,\"process_start_monotonic_ms\":%lld,"
             "\"interval_s\":%d,\"forced_refresh_ms\":%d,\"panel\":\"%s\",\"orientation\":\"%s\",\"dark_theme\":%s,\"state\":\"%s\",",
             (unsigned long long)s.sequence, s.reason, s.final ? "true" : "false", h.pid, h.displayTid,
             (unsigned long long)h.processStartTicks, bootId, (long long)s.monotonicMs, (long long)s.boottimeMs,
             (long long)h.processStartMs, h.intervalS, h.forcedRefreshMs, h.rbw ? "rbw" : "mono",
             s.landscape ? "landscape" : "portrait", s.darkTheme ? "true" : "false", displayStateName(s.state));
    j.printf("\"framebuffer\":{\"xres\":%u,\"yres\":%u,\"xres_virtual\":%u,\"yres_virtual\":%u,\"line_length\":%u,"
             "\"bits_per_pixel\":%u,\"mapped_bytes\":%llu},",
             h.fbXres, h.fbYres, h.fbXresVirtual, h.fbYresVirtual, h.fbLineLength, h.fbBpp, (unsigned long long)h.fbMapBytes);
    j.printf("\"spi\":{\"requested_clock_hz\":%u,\"mode\":%d,\"bits_per_word\":%d,\"frame_bytes\":%d,\"chunk_bytes\":%d,"
             "\"chunks\":%d,\"caset\":[%d,%d],\"raset\":[%d,%d]},",
             h.spiRequestedHz, h.spiMode, h.spiBits, h.transfer.frameBytes, h.transfer.chunkBytes, h.transfer.chunks,
             h.transfer.columnStart, h.transfer.columnStart + h.transfer.columnCount - 1, h.transfer.rowStart,
             h.transfer.rowStart + h.transfer.rowCount - 1);
    j.printf("\"recovery\":{\"consecutive_frame_failures\":%d,\"max_consecutive_frame_failures\":%d,\"last_error\":",
             s.consecutiveFrameFailures, s.maxConsecutiveFrameFailures);
    if (s.lastError.valid())
        j.printf("{\"op\":\"%s\",\"errno\":%d,\"detail\":%d,\"expected\":%ld,\"actual\":%ld}}", ioOpName(s.lastError.op),
                 s.lastError.err, s.lastError.detail, s.lastError.expected, s.lastError.actual);
    else
        j.raw("null}");
    j.raw(",\"histogram_bounds_us\":[");
    for (int i = 0; i < HistBins - 1; ++i)
        j.printf("%s%u", i ? "," : "", HistBoundsUs[i]);
    j.raw("],\"interval\":");
    jsonBlock(j, s.interval);
    j.raw(",\"cumulative\":");
    jsonBlock(j, s.cumulative);
    j.printf(",\"publisher\":{\"dropped_snapshots\":%llu,\"write_errors\":%llu}}\n",
             (unsigned long long)droppedOffers, (unsigned long long)writeErrors);
    return j.length();
}

// ── Publication ───────────────────────────────────────────────────────────

/* Writes `data` to `path` atomically: `path`.tmp, then rename. Returns 0 or
   errno. Non-blocking for the display thread: only StatsPublisher calls it. */
inline int writeFileAtomic(const std::string &path, const char *data, size_t len)
{
    const std::string tmp = path + ".tmp";
    const int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0)
        return errno;
    size_t done = 0;
    while (done < len) {
        const ssize_t n = ::write(fd, data + done, len - done);
        if (n < 0) {
            if (errno == EINTR) continue;
            const int e = errno;
            ::close(fd);
            ::unlink(tmp.c_str());
            return e;
        }
        done += size_t(n);
    }
    if (::close(fd) != 0) {
        const int e = errno;
        ::unlink(tmp.c_str());
        return e;
    }
    if (::rename(tmp.c_str(), path.c_str()) != 0) {
        const int e = errno;
        ::unlink(tmp.c_str());
        return e;
    }
    return 0;
}

/* The writer thread shares its state through a shared_ptr, so a writer
   stuck in a blocking kernel write can be detached safely: the display
   thread never waits for it beyond a bounded time, and the state lives until
   the writer returns (or the process exits). */
class StatsPublisher {
    static void setCurrentThreadName(const char *name)
    {
#ifdef __linux__
        pthread_setname_np(pthread_self(), name);
#else
        (void)name;
#endif
    }

public:
    // Bounds for the terminal snapshot and for stopping the writer.
    static const int FinalWaitMs = 1000;
    static const int StopWaitMs = 1000;
    // Linux comm of the writer thread (at most 15 characters).
    static constexpr const char *ThreadName = "DisplayStats";

    explicit StatsPublisher(const std::string &path, const std::string &bootId = std::string())
        : mShared(std::make_shared<Shared>(path, bootId))
    {
        // Created before the display thread switches to SCHED_FIFO, so it
        // runs SCHED_OTHER; set explicitly in case it inherits a RT policy.
        std::shared_ptr<Shared> state = mShared;
        mThread = std::thread([state] { loop(state); });
    }
    ~StatsPublisher() { stop(); }

    /* Display thread, once per interval: never blocks. Returns false (and
       counts it) when the writer holds the slot; the next interval carries
       the cumulative figures anyway. */
    bool offer(const Snapshot &s)
    {
        Shared &sh = *mShared;
        std::unique_lock<std::mutex> lk(sh.mutex, std::try_to_lock);
        if (!lk.owns_lock() || sh.stop) {
            sh.dropped.fetch_add(1);
            return false;
        }
        if (sh.pending)
            sh.dropped.fetch_add(1);   // an older one was not written yet
        sh.slot = s;
        sh.pending = true;
        lk.unlock();
        sh.cv.notify_one();
        return true;
    }

    /* Terminal snapshot (display stopping or unavailable), so that it exists
       although the display thread exits. Waits at most FinalWaitMs for it to
       be written; returns false if it was not (writer busy or blocked). */
    bool publishFinal(const Snapshot &s, int waitMs = FinalWaitMs)
    {
        Shared &sh = *mShared;
        std::unique_lock<std::mutex> lk(sh.mutex);
        if (sh.stop)
            return false;
        if (sh.pending)
            sh.dropped.fetch_add(1);
        sh.slot = s;
        sh.pending = true;
        const uint64_t target = ++sh.offered;
        sh.cv.notify_all();
        return sh.cv.wait_for(lk, std::chrono::milliseconds(waitMs),
                              [&] { return sh.written >= target || sh.exited; }) && sh.written >= target;
    }

    /* Ends the writer: a pending snapshot is still written. Waits at most
       waitMs; returns false and detaches the writer if it is still busy
       (blocked write), so the caller is never held indefinitely. */
    bool stop(int waitMs = StopWaitMs)
    {
        if (!mThread.joinable())
            return mStopped;
        Shared &sh = *mShared;
        std::unique_lock<std::mutex> lk(sh.mutex);
        sh.stop = true;
        sh.cv.notify_all();
        const bool exited = sh.cv.wait_for(lk, std::chrono::milliseconds(waitMs), [&] { return sh.exited; });
        lk.unlock();
        if (exited)
            mThread.join();
        else
            mThread.detach();
        mStopped = exited;
        return exited;
    }

    uint64_t dropped() const { return mShared->dropped.load(); }
    uint64_t writeErrors() const { return mShared->writeErrors.load(); }
    uint64_t writes() const { return mShared->writes.load(); }
    int lastWriteError() const { return mShared->lastError.load(); }

private:
    struct Shared {
        Shared(const std::string &p, const std::string &b) : path(p), bootId(b) {}
        const std::string path;
        const std::string bootId;
        std::mutex mutex;
        std::condition_variable cv;
        Snapshot slot;              // guarded by mutex
        bool pending = false;
        bool stop = false;
        bool exited = false;
        uint64_t offered = 0;       // final snapshots requested
        uint64_t written = 0;       // final snapshots handled
        std::atomic<uint64_t> dropped{0};
        std::atomic<uint64_t> writeErrors{0};
        std::atomic<uint64_t> writes{0};
        std::atomic<int> lastError{0};
    };

    static void loop(std::shared_ptr<Shared> state)
    {
        // Own Linux name: the thread would otherwise inherit its creator's
        // ("Fb2SPIThread"), and /proc CPU selection by name is ambiguous.
        setCurrentThreadName(ThreadName);
        struct sched_param sp;
        std::memset(&sp, 0, sizeof sp);
        pthread_setschedparam(pthread_self(), SCHED_OTHER, &sp);
        Shared &sh = *state;
        static const size_t BufSize = 16384;
        std::unique_ptr<char[]> buf(new char[BufSize]);
        std::unique_ptr<Snapshot> local(new Snapshot());
        std::unique_lock<std::mutex> lk(sh.mutex);
        for (;;) {
            sh.cv.wait(lk, [&] { return sh.pending || sh.stop; });
            if (!sh.pending && sh.stop)
                break;
            *local = sh.slot;
            sh.pending = false;
            const uint64_t target = sh.offered;
            lk.unlock();
            const size_t len = formatSnapshotJson(*local, sh.bootId.c_str(), sh.dropped.load(), sh.writeErrors.load(),
                                                  buf.get(), BufSize);
            const int err = len ? writeFileAtomic(sh.path, buf.get(), len) : EOVERFLOW;
            if (err) {
                sh.writeErrors.fetch_add(1);
                sh.lastError.store(err);
            } else {
                sh.writes.fetch_add(1);
            }
            lk.lock();
            sh.written = target > sh.written ? target : sh.written;
            sh.cv.notify_all();
        }
        sh.exited = true;
        sh.cv.notify_all();
    }

    std::shared_ptr<Shared> mShared;
    std::thread mThread;
    bool mStopped = false;
};

// Start time of this process, /proc/self/stat field 22 (0 if unavailable).
inline uint64_t readProcessStartTicks(const char *path = "/proc/self/stat")
{
    char buf[1024] = {0};
    const int fd = ::open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return 0;
    const ssize_t n = ::read(fd, buf, sizeof buf - 1);
    ::close(fd);
    if (n <= 0)
        return 0;
    const char *p = std::strrchr(buf, ')');      // comm may contain spaces
    if (!p)
        return 0;
    int field = 2;                               // the field ending at ')'
    unsigned long long v = 0;
    for (++p; *p; ++p) {
        if (*p == ' ') {
            ++field;
            if (field == 22) {
                if (std::sscanf(p + 1, "%llu", &v) != 1)
                    return 0;
                return v;
            }
        }
    }
    return 0;
}

// Boot identifier for stale-snapshot detection ("" if unavailable).
inline std::string readBootId(const char *path = "/proc/sys/kernel/random/boot_id")
{
    char buf[64] = {0};
    const int fd = ::open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return std::string();
    const ssize_t n = ::read(fd, buf, sizeof buf - 1);
    ::close(fd);
    std::string id(buf, n > 0 ? size_t(n) : 0);
    while (!id.empty() && (id.back() == '\n' || id.back() == ' '))
        id.pop_back();
    for (char c : id)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || c == '-'))
            return std::string();
    return id;
}

} // namespace St7306

#endif // ST7306DISPLAYSTATS_H
