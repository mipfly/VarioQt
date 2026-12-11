#ifndef TAKEOFFDETECT_H
#define TAKEOFFDETECT_H

#include <QObject>
#include <QTimer>
#include <QElapsedTimer>
#include <functional>

class TakeoffDetect : public QObject
{
    Q_OBJECT
public:
    // Ordinary tests may inject a pure, nonnegative monotonic clock. Production
    // uses this detector's lifetime QElapsedTimer, never router/source time.
    using MonotonicNow = std::function<qint64()>;
    TakeoffDetect(QObject *parent = nullptr, MonotonicNow now = MonotonicNow());

    struct Evidence {
        bool known = false, hasTakenOff = false;
        bool evaluating = false, flying = false;
        bool flightActive = false, landingPending = false, landingCompleted = false;
        bool manualLandingInhibited = false;
        int pendingCount = 0;
        qint64 elapsedSinceLandingMs = -1;
    };
    Evidence evidence() const; // owner-thread owned observation; never invokes timer
    bool flying() const;
    // Manual flight termination bypassing GNSS/speed/15s prerequisites.
    bool manualLand();
    // A source/cache reset is not a landing; retain flight/cooldown provenance.
    void resetSourceState() {
        mCount = 0; mFlying = false; mSimTickAccumMs = 0;
        mManualLandingInhibited = false; mRearmRestCount = 0;
    }
    void resetSourceHistory() {
        mCount = 0; mSimTickAccumMs = 0;
        mManualLandingInhibited = false; mRearmRestCount = 0;
    } // silent, preserves ID/configuration

    int flightId() const;

private:
    QElapsedTimer mLifecycleClock;
    MonotonicNow mNow;
    // Internal event association only, not a provider revision or entry ticket.
    quint64 mFlightCycle = 0;
    qint64 mLandingAtMs = -1;
    bool mLifecycleKnown = true;
    bool mEvaluating = false, mFlightActive = false;
    bool mLandingPending = false, mLandingCompleted = false;
    QTimer m1SecondTimer;
    bool mFlying = false;
    bool mManualLandingInhibited = false;
    int mRearmRestCount = 0;
    int mCount = 0;
    int mFlightId = 0;
    qint64 mSimTickAccumMs = 0;

    const int mTakeoffLimit = 5;
    const int mLandLimit = 15;
    const int mRearmLimit = 3;
    const float mVSpeedLimit = 0.7;

private slots:
    void timerTick();

signals:
    void takeoffCandidate();
    void automaticLandingCompleted();
    void takeoff();
    void landed();
};

#endif // TAKEOFFDETECT_H
