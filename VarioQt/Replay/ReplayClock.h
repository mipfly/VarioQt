#ifndef REPLAYCLOCK_H
#define REPLAYCLOCK_H
#include <QElapsedTimer>
#include <functional>

// Rate-scaled monotonic scheduling time, distinct from the last committed source frame.
// An injected clock must be pure, monotonic, nonnegative and owner-thread-only.
class ReplayClock {
public:
    using Now = std::function<qint64()>;
    explicit ReplayClock(Now now = Now());
    ReplayClock(const ReplayClock &) = delete;
    ReplayClock &operator=(const ReplayClock &) = delete;
    bool play();
    bool pause();
    bool resume();
    void stop();
    bool setRate(int rate); // legacy 1/2/4/16, native Desktop additionally 5/10; started only, not after EOF
    int rate() const { return mRate; }
    bool finish(qint64 sourceTimeMs);
    qint64 elapsedMs() const; // -1 on a bad injected clock/overflow
    bool running() const { return mRunning; }
private:
    QElapsedTimer mTimer;
    Now mNow;
    qint64 mHeld = 0, mAnchor = 0;
    int mRate = 1;
    bool mRunning = false, mStarted = false, mFinished = false;
};
#endif
