#include "ReplayClock.h"
#include "Application/PlaybackPolicy.h"
#include <limits>
ReplayClock::ReplayClock(Now now) : mNow(std::move(now)) {
    mTimer.start();
    if (!mNow) mNow = [this] { return mTimer.elapsed(); };
}
bool ReplayClock::play() {
    if (mStarted) return false;
    mAnchor = mNow(); mRunning = mAnchor >= 0; mStarted = mRunning; return mRunning;
}
qint64 ReplayClock::elapsedMs() const {
    if (!mRunning) return mHeld;
    const qint64 now = mNow();
    if (now < mAnchor || now - mAnchor > (std::numeric_limits<qint64>::max() - mHeld) / mRate) return -1;
    return mHeld + (now - mAnchor) * mRate;
}
bool ReplayClock::pause() {
    if (!mRunning) return false;
    const qint64 elapsed = elapsedMs(); if (elapsed < 0) return false;
    mHeld = elapsed; mRunning = false; return true;
}
bool ReplayClock::resume() {
    if (!mStarted || mFinished || mRunning) return false;
    mAnchor = mNow(); mRunning = mAnchor >= 0; return mRunning;
}
void ReplayClock::stop() { mRate = 1; mHeld = mAnchor = 0; mRunning = mStarted = mFinished = false; }
bool ReplayClock::finish(qint64 ms) {
    if (!mStarted || ms < 0) return false;
    mHeld = ms; mRunning = false; mFinished = true; return true;
}

bool ReplayClock::setRate(int rate) {
    const bool allowed = PlaybackPolicy::clockRateAllowed(rate);
    if (!mStarted || mFinished || !allowed) return false;
    if (mRunning) {
        // Read the monotonic clock once: settle the old slope, then reanchor.
        const qint64 now = mNow();
        if (now < mAnchor || now - mAnchor > (std::numeric_limits<qint64>::max() - mHeld) / mRate) return false;
        mHeld += (now - mAnchor) * mRate;
        mAnchor = now;
    }
    mRate = rate;
    return true;
}
