#ifndef ST7306FRAMESYNC_H
#define ST7306FRAMESYNC_H

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>

/* Frame loop synchronisation of the ST7306 driver (Threads/Fb2SPIThread).
   Free of SPI, GPIO, framebuffer and Qt, so the production loop control can
   be tested on the host (including under ThreadSanitizer).

   Other threads only request things: an update, a stop, an orientation or a
   theme. The display thread reads them once per frame (FrameState), so the
   lookup table rebuild and the packing of one frame always see the same
   orientation and theme. The hot path takes no lock beyond the existing
   wait on the update condition variable. */
namespace St7306 {

// Orientation and theme as read once at the start of a frame.
struct FrameState {
    bool landscape;
    bool darkTheme;
};

class FrameSync {
public:
    enum class Wake { Frame, Stop };

    // ── Any thread ─────────────────────────────────────────────────────────
    void requestUpdate()
    {
        {
            std::lock_guard<std::mutex> lk(mMutex);
            ++mRequests;
            if (mUpdatePending)
                ++mCoalesced;
            mUpdatePending = true;
        }
        mCv.notify_one();
    }

    /* Sticky: once requested, every later waitForFrame() returns Stop. Set
       under the mutex so a waiter cannot miss the wake-up. */
    void requestStop()
    {
        {
            std::lock_guard<std::mutex> lk(mMutex);
            mStop.store(true);
        }
        mCv.notify_all();
    }

    bool stopRequested() const { return mStop.load(); }

    // Returns true (and wakes the loop) when the orientation changed.
    bool setLandscape(bool landscape)
    {
        if (mLandscape.exchange(landscape) == landscape)
            return false;
        mOrientationChanges.fetch_add(1, std::memory_order_relaxed);
        requestUpdate();
        return true;
    }

    void setDarkTheme(bool dark)
    {
        if (mDarkTheme.exchange(dark) != dark)
            mThemeChanges.fetch_add(1, std::memory_order_relaxed);
    }

    FrameState state() const
    {
        FrameState s;
        s.landscape = mLandscape.load();
        s.darkTheme = mDarkTheme.load();
        return s;
    }

    // ── Display thread ─────────────────────────────────────────────────────
    /* Waits for an update request or the base-rate period, whichever comes
       first, consuming the request; returns Stop as soon as a stop has been
       requested (before or during the wait). */
    Wake waitForFrame(std::chrono::milliseconds period)
    {
        std::unique_lock<std::mutex> lk(mMutex);
        mCv.wait_for(lk, period, [this] { return mUpdatePending || mStop.load(); });
        if (mStop.load())
            return Wake::Stop;
        if (mUpdatePending)
            ++mRequestWakeups;
        else
            ++mPeriodicWakeups;
        mUpdatePending = false;
        return Wake::Frame;
    }

    /* Request statistics (cumulative), for the optional diagnostics: read
       once per interval. */
    struct Counters {
        uint64_t requests, coalesced, requestWakeups, periodicWakeups, orientationChanges, themeChanges;
    };
    Counters counters()
    {
        std::lock_guard<std::mutex> lk(mMutex);
        Counters c = {mRequests, mCoalesced, mRequestWakeups, mPeriodicWakeups,
                      mOrientationChanges.load(std::memory_order_relaxed), mThemeChanges.load(std::memory_order_relaxed)};
        return c;
    }

    /* Recovery backoff: waits up to `duration` for a stop request and
       returns true if one was made (update requests do not end it). */
    bool waitForStop(std::chrono::milliseconds duration)
    {
        std::unique_lock<std::mutex> lk(mMutex);
        return mCv.wait_for(lk, duration, [this] { return mStop.load(); });
    }

private:
    std::mutex mMutex;
    std::condition_variable mCv;
    bool mUpdatePending = false;          // guarded by mMutex
    uint64_t mRequests = 0, mCoalesced = 0, mRequestWakeups = 0, mPeriodicWakeups = 0;   // guarded by mMutex
    std::atomic<uint64_t> mOrientationChanges{0};
    std::atomic<uint64_t> mThemeChanges{0};
    std::atomic<bool> mStop{false};
    std::atomic<bool> mLandscape{false};
    std::atomic<bool> mDarkTheme{false};
};

/* The production frame loop: one frame per wake-up until a stop is
   requested. A frame already started is completed (its snapshot is sent);
   no new frame starts after the stop. `frame(FrameState)` does the work. */
template <typename Frame>
inline void runFrameLoop(FrameSync &sync, std::chrono::milliseconds period, Frame &&frame)
{
    while (sync.waitForFrame(period) == FrameSync::Wake::Frame)
        frame(sync.state());
}

/* As runFrameLoop, for a frame body returning false when the loop must end
   (display unavailable). */
template <typename Frame>
inline void runFrameLoopUntil(FrameSync &sync, std::chrono::milliseconds period, Frame &&frame)
{
    while (sync.waitForFrame(period) == FrameSync::Wake::Frame)
        if (!frame(sync.state()))
            return;
}

/* Display-thread record of the orientation the lookup table holds. A
   requested orientation the framebuffer cannot serve is remembered, so it is
   neither retried nor reported on every frame (the framebuffer geometry is
   read once per run); the table keeps the last valid orientation. */
class LutOrientation {
public:
    explicit LutOrientation(bool built) : mBuilt(built) {}
    bool built() const { return mBuilt; }
    bool needsBuild(bool wanted) const { return wanted != mBuilt && !(mRejectedValid && mRejected == wanted); }
    void succeeded(bool wanted) { mBuilt = wanted; mRejectedValid = false; }
    void failed(bool wanted) { mRejected = wanted; mRejectedValid = true; }

private:
    bool mBuilt;
    bool mRejected = false;
    bool mRejectedValid = false;
};

/* Rate limit for a recurring exceptional condition: the first occurrence is
   reported at once, later ones are counted and reported together at most
   once per interval. note() returns the number of occurrences to report now
   (0: suppressed). */
class EventThrottle {
public:
    explicit EventThrottle(int64_t intervalMs) : mIntervalMs(intervalMs) {}
    uint32_t note(int64_t nowMs)
    {
        ++mPending;
        if (mReported && nowMs - mLastMs < mIntervalMs)
            return 0;
        mReported = true;
        mLastMs = nowMs;
        const uint32_t n = mPending;
        mPending = 0;
        return n;
    }

private:
    int64_t mIntervalMs;
    int64_t mLastMs = 0;
    uint32_t mPending = 0;
    bool mReported = false;
};

} // namespace St7306

#endif // ST7306FRAMESYNC_H
