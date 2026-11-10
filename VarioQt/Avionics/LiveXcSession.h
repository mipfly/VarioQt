#ifndef LIVEXCSESSION_H
#define LIVEXCSESSION_H
#include "FlightDataRouter.h"
#include "Utils/LiveXcJobService.h"
#include <QElapsedTimer>
#include <QTimer>
class TakeoffDetect;

// Application-thread flight owner, independent of pages/widgets/recording.
// Source reset aborts the metric epoch; GPS loss only starts a future run break.
class LiveXcSession : public QObject {
    Q_OBJECT
public:
    using MonotonicNow=std::function<qint64()>;
    enum class State { Disabled, Grounded, Flying, Landed, Invalidated, Shutdown };
    struct Config {
        int optimizationIntervalMs=5000;
        qint64 outageAfterMs=5000;
        XcOptimization::ScoringPolicy scoring;
        XcOptimization::Limits limits; // may lower, never raise Phase 1 defaults
    };
    struct Value {
        State state=State::Disabled;
        LiveXcEpoch epoch;
        bool available=false, gpsAvailable=false, stale=true; // GPS coverage freezes at landing
        bool inputExhausted=false, storageFailed=false, clockFailed=false, hadOutage=false;
        bool finalResult=false, calculationFailed=false;
        double metersPerSecond=0;
        qint64 elapsedFlightMs=-1, resultAgeMs=-1, inputAgeMs=-1;
        std::size_t historyPoints=0, historyCapacityBytes=0;
        quint64 revision=0, resultRevision=0, latestObservationId=0, rejectedPositions=0;
        XcOptimization::Route route;
        LiveXcCompletion lastAttempt; // cutoff/completeness/interruptions remain independent of retained route
    };
    explicit LiveXcSession(QObject *parent=nullptr);
    LiveXcSession(const Config &, QObject *parent=nullptr, MonotonicNow now=MonotonicNow(),
                  LiveXcJobService::Calculator calculator=LiveXcJobService::Calculator());
    ~LiveXcSession() override;
    bool initialize(FlightDataRouter &, TakeoffDetect &); // once; refuses mid-flight attachment
    Value value() const;
    LiveXcSnapshot snapshot() const; // immutable shared handle; external retention is caller-owned memory
    bool requestOptimization(); // schedules only; no optimization on this thread
    bool acceptResult(const LiveXcCompletion &); // epoch/prefix checked owner-thread publication boundary
    LiveXcJobService::Counters jobCounters() const { return mJobs.counters(); }
    bool jobActive() const { return mJobs.active(); }
    bool jobPending() const { return mJobs.pending(); }
    bool requestSourceQuiescence(quint64 request) { return mJobs.requestQuiescence(request); }
    LiveXcJobService::Quiescence sourceQuiescence() const { return mJobs.quiescence(); }
    bool releaseSourceQuiescence(quint64 request) { return mJobs.releaseQuiescence(request); }
    void shutdown();
signals:
    void updated();
private:
    void takeoff();
    void landing();
    void position(LiveGpsObservation);
    void invalidate(quint64 source);
    void tick();
    qint64 monotonicNow() const;
    bool live() const;
    const Config mConfig;
    QElapsedTimer mClock;
    MonotonicNow mNow;
    LiveXcJobService mJobs;
    QTimer mTimer;
    QPointer<FlightDataRouter> mRouter;
    QPointer<TakeoffDetect> mDetector;
    std::shared_ptr<std::vector<XcOptimization::Point>> mHistory;
    State mState=State::Disabled;
    LiveXcEpoch mEpoch;
    quint64 mFlightSerial=0, mRevision=0, mSubmittedRevision=0, mTakeoffReceipt=0;
    quint64 mLatestObservation=0, mRejected=0;
    qint64 mTakeoffMs=-1, mLandingMs=-1, mLastReceiptMs=-1, mPublishedMs=-1;
    qint64 mHistoryReceiptMs=-1;
    mutable qint64 mLastClockMs=-1;
    mutable bool mClockFailed=false;
    bool mInitialized=false, mInputExhausted=false, mStorageFailed=false;
    bool mSubmissionFailed=false, mFinalRequested=false;
    bool mPendingBreak=false, mGpsAvailable=false, mHadOutage=false;
    XcOptimization::Route mBest;
    LiveXcCompletion mLast;
};
#endif
