#ifndef PLAYBACKSCHEDULER_H
#define PLAYBACKSCHEDULER_H
#include "ReplayClock.h"
#include "IgcFrameAdapter.h"
#include <memory>

// Pure owner-thread cursor. A submission is NOT a commit. At most one pending
// immutable frame; acknowledge its exact source/identity after real commit.
class PlaybackScheduler {
public:
    using Snapshot = std::shared_ptr<const IgcReplayReader::Result>;
    using Submit = std::function<bool(const FlightDataFrame &)>;
    using WorkNow = std::function<qint64()>; // monotonic nanoseconds, testable budget
    enum class Error { None, InvalidInput, Clock, Conversion, Submission };
    struct Turn { int submitted = 0; bool budgetExpired = false; };
    explicit PlaybackScheduler(ReplayClock::Now now = {}, WorkNow workNow = {});
    ~PlaybackScheduler() = default;
    PlaybackScheduler(const PlaybackScheduler &) = delete;
    PlaybackScheduler &operator=(const PlaybackScheduler &) = delete;
    bool prepare(Snapshot recording, FlightSourceToken token, quint64 base = 1);
    bool play();
    bool pause();
    bool resume();
    void stop();
    bool setRate(int rate);
    int rate() const { return mClock.rate(); }
    Turn pump(const Submit &submit);
    bool acknowledge(FlightSourceToken source, quint64 observationId);
    bool pending() const { return mPending; }
    quint64 pendingId() const { return mPending ? mBase + quint64(mIndex) : 0; }
    bool ended() const { return mEnded; }
    Error error() const { return mError; }
    int committedCount() const { return mIndex; }
    qint64 committedTimeMs() const { return mCommitted; }
    qint64 elapsedMs() const { return mClock.elapsedMs(); }
private:
    ReplayClock mClock;
    QElapsedTimer mWorkTimer;
    WorkNow mWorkNow;
    Snapshot mRecording;
    FlightSourceToken mToken;
    quint64 mBase = 1;
    int mIndex = 0;
    qint64 mCommitted = -1;
    bool mStarted = false, mPlaying = false, mPending = false, mEnded = false, mPumping = false;
    Error mError = Error::None;
    std::shared_ptr<char> mEpoch = std::make_shared<char>();
};
#endif
