#include "PlaybackScheduler.h"
#include <limits>
PlaybackScheduler::PlaybackScheduler(ReplayClock::Now now, WorkNow workNow)
    : mClock(std::move(now)), mWorkNow(std::move(workNow)) {
    mWorkTimer.start();
    if (!mWorkNow) mWorkNow = [this] { return mWorkTimer.nsecsElapsed(); };
}
void PlaybackScheduler::stop() {
    mEpoch = std::make_shared<char>(); // retire reentrant pump/callback observations
    mClock.stop(); mRecording.reset(); mIndex = 0; mCommitted = -1;
    mStarted = mPlaying = mPending = mEnded = mPumping = false; mError = Error::None;
}
bool PlaybackScheduler::prepare(Snapshot r, FlightSourceToken token, quint64 base) {
    stop();
    if (!r || !r->ok || r->samples.isEmpty() || !base || token.receivedAtMs < -1 || token.origin != FlightSourceOrigin::Replay
        || quint64(r->samples.size()-1) > std::numeric_limits<quint64>::max()-base) {
        mError = Error::InvalidInput; return false;
    }
    mRecording = std::move(r); mToken = token; mBase = base; return true;
}
bool PlaybackScheduler::play() {
    if (!mRecording || mStarted || mPlaying || mEnded || mIndex || mError != Error::None) return false;
    mStarted = true; mPlaying = mClock.play(); if (!mPlaying) mError = Error::Clock; return mPlaying;
}
bool PlaybackScheduler::pause() {
    if (!mPlaying || !mClock.pause()) return false;
    mPlaying = false; return true;
}
bool PlaybackScheduler::resume() {
    if (!mRecording || !mStarted || mPlaying || mEnded || mError != Error::None || !mClock.resume()) return false;
    mPlaying = true; return true;
}
bool PlaybackScheduler::acknowledge(FlightSourceToken source, quint64 id) {
    if (!mPending || source.origin != mToken.origin || source.generation != mToken.generation
        || source.receipt != mToken.receipt || source.receivedAtMs != mToken.receivedAtMs || id != pendingId()) return false;
    mCommitted = mRecording->samples.at(mIndex).flightTimeMs(); ++mIndex; mPending = false;
    if (mIndex == mRecording->samples.size()) {
        mEnded = true; mPlaying = false; mClock.finish(mCommitted);
    }
    return true;
}
PlaybackScheduler::Turn PlaybackScheduler::pump(const Submit &submit) {
    Turn turn;
    if (!mPlaying || mPending || mPumping || !submit) return turn;
    mPumping = true;
    const std::weak_ptr<char> epoch = mEpoch;
    const auto output = submit; // callback can destroy its owner/storage
    const qint64 start = mWorkNow();
    while (mPlaying && !mPending && turn.submitted < 32) {
        const qint64 work = mWorkNow();
        if (start < 0 || work < start) { mError = Error::Clock; mPlaying = false; break; }
        if (work-start >= 2000000) { turn.budgetExpired = true; break; }
        const qint64 now = mClock.elapsedMs();
        if (now < 0) { mError = Error::Clock; mPlaying = false; break; }
        if (mRecording->samples.at(mIndex).flightTimeMs() > now) break;
        const auto value = IgcFrameAdapter::convert(*mRecording,mIndex,mToken,mBase);
        if (!value.ok()) { mError = Error::Conversion; mPlaying = false; break; }
        mPending = true; ++turn.submitted;
        const bool accepted = output(value.frame);
        if (epoch.expired()) return turn; // Stop/reprepare/destruction: no further member access
        if (!accepted) { mError = Error::Submission; mPlaying = false; mPending = false; break; }
    }
    mPumping = false; return turn;
}

bool PlaybackScheduler::setRate(int rate) {
    if (!mStarted || mEnded || mError != Error::None) return false;
    return mClock.setRate(rate); // preserves cursor, pending identity and commit state
}
