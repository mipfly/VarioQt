#include "LiveXcSession.h"
#include "TakeoffDetect.h"
#include <QCoreApplication>
#include <QThread>
#include <algorithm>
#include <limits>
#include <utility>

LiveXcSession::LiveXcSession(QObject *parent) : LiveXcSession(Config(),parent) {}
LiveXcSession::LiveXcSession(const Config &config, QObject *parent, MonotonicNow now,
                           LiveXcJobService::Calculator calculator)
    : QObject(parent), mConfig(config), mNow(std::move(now)), mJobs(this,std::move(calculator)), mTimer(this) {
    mClock.start();
    if (!mNow) mNow=[this] { return mClock.elapsed(); };
    connect(&mTimer,&QTimer::timeout,this,&LiveXcSession::tick);
    connect(&mJobs,&LiveXcJobService::resultReady,this,&LiveXcSession::acceptResult,Qt::DirectConnection);
    if (QCoreApplication::instance()) connect(QCoreApplication::instance(),&QCoreApplication::aboutToQuit,
                                             this,&LiveXcSession::shutdown);
}
LiveXcSession::~LiveXcSession() { shutdown(); }
bool LiveXcSession::initialize(FlightDataRouter &router, TakeoffDetect &detector) {
    const auto evidence=detector.evidence();
    if (QThread::currentThread()!=thread() || router.thread()!=thread() || detector.thread()!=thread()
        || mState!=State::Disabled || !evidence.known || evidence.flightActive || evidence.flying
        || !router.liveSideEffectsAllowed() || router.transitionPending()
        || mConfig.optimizationIntervalMs<=0 || mConfig.outageAfterMs<=0
        || !LiveXcJobService::validLimits(mConfig.limits) || !mJobs.initialize()) return false;
    mRouter=&router; mDetector=&detector; mInitialized=true; mState=State::Grounded;
    mEpoch.source=router.transitionToken().generation;
    connect(&router,&FlightDataRouter::livePositionObserved,this,&LiveXcSession::position,Qt::DirectConnection);
    connect(&router,&FlightDataRouter::sourceResetRequired,this,&LiveXcSession::invalidate,Qt::DirectConnection);
    connect(&router,&FlightDataRouter::publicationUnwound,this,[this] {
        if (mState==State::Landed && !mFinalRequested) requestOptimization();
    });
    connect(&router,&QObject::destroyed,this,[this] { invalidate(mEpoch.source); });
    connect(&detector,&QObject::destroyed,this,[this] { invalidate(mEpoch.source); });
    connect(&detector,&TakeoffDetect::takeoff,this,&LiveXcSession::takeoff,Qt::DirectConnection);
    connect(&detector,&TakeoffDetect::landed,this,&LiveXcSession::landing,Qt::DirectConnection);
    return true;
}
qint64 LiveXcSession::monotonicNow() const {
    const qint64 now=mNow();
    if (now<0 || now<mLastClockMs) mClockFailed=true;
    mLastClockMs=std::max(now,mLastClockMs); return now;
}
bool LiveXcSession::live() const {
    return mInitialized && mRouter && mDetector && mRouter->liveSideEffectsAllowed()
        && !mRouter->transitionPending() && mRouter->transitionToken().generation==mEpoch.source;
}
void LiveXcSession::takeoff() {
    if (!live() || mState==State::Flying || mFlightSerial==std::numeric_limits<quint64>::max()) return;
    const qint64 now=monotonicNow();
    if (mClockFailed) return;
    mJobs.cancel(); mEpoch.flight=++mFlightSerial; mJobs.activate(mEpoch);
    mState=State::Flying; mTakeoffMs=now; mLandingMs=-1;
    mTakeoffReceipt=mRouter->liveReceiptSequence();
    mHistory.reset(); mBest=XcOptimization::Route(); mLast=LiveXcCompletion();
    mRevision=mSubmittedRevision=mLatestObservation=mRejected=0;
    mInputExhausted=mStorageFailed=mPendingBreak=mGpsAvailable=mHadOutage=mSubmissionFailed=false;
    mFinalRequested=false;
    mLastReceiptMs=mPublishedMs=mHistoryReceiptMs=-1;
    try {
        mHistory=std::make_shared<std::vector<XcOptimization::Point>>();
        mHistory->reserve(mConfig.limits.maximumInputPoints);
        if (mHistory->capacity()>mConfig.limits.maximumInputPoints) { mHistory.reset(); mStorageFailed=true; }
    } catch (const std::bad_alloc &) { mHistory.reset(); mStorageFailed=true; }
    mTimer.start(mConfig.optimizationIntervalMs);
    emit updated();
}
void LiveXcSession::landing() {
    if (!live() || mState!=State::Flying) return;
    if (mLastReceiptMs<0 || mRouter->nowMs()-mLastReceiptMs>mConfig.outageAfterMs) mGpsAvailable=false;
    mLandingMs=monotonicNow(); mState=State::Landed; mTimer.stop();
    mJobs.cancel();
    requestOptimization(); // one final immutable snapshot, superseding active work
    emit updated();
}
void LiveXcSession::position(LiveGpsObservation o) {
    if (!live() || mState!=State::Flying || o.source.origin!=FlightSourceOrigin::Live
        || o.source.generation!=mEpoch.source) return;
    mLatestObservation=o.observationId;
    if (o.source.receipt<=mTakeoffReceipt) { ++mRejected; emit updated(); return; }
    if (o.status!=LiveGpsObservation::Status::Qualified) {
        ++mRejected;
        if (o.status!=LiveGpsObservation::Status::Duplicate) {
            mPendingBreak=true; mGpsAvailable=false; mHadOutage=true;
        }
        emit updated(); return;
    }
    if (mLastReceiptMs>=0 && o.source.receivedAtMs-mLastReceiptMs>mConfig.outageAfterMs) {
        mPendingBreak=true; mHadOutage=true;
    }
    mLastReceiptMs=o.source.receivedAtMs; mGpsAvailable=true;
    if (mInputExhausted || mStorageFailed || !mHistory) { emit updated(); return; }
    if (mHistory->size()==mConfig.limits.maximumInputPoints) {
        mInputExhausted=true; ++mRevision; emit updated(); return;
    }
    // Defensive checks also protect ordinary-instance producers/test fixtures.
    if (!o.observationId || o.fixSequenceTimeMs<0 || (!mHistory->empty()
        && (o.observationId<=mHistory->back().id || o.fixSequenceTimeMs<=mHistory->back().timeMs))) {
        ++mRejected; mPendingBreak=true; mGpsAvailable=false; mHadOutage=true; emit updated(); return;
    }
    if (!mHistory->empty() && o.fixSequenceTimeMs-mHistory->back().timeMs>XcOptimization::EligibilityPolicy().maximumGapMs) {
        mPendingBreak=true; mHadOutage=true;
    }
    try {
        if (!mHistory.unique()) {
            auto copy=std::make_shared<std::vector<XcOptimization::Point>>();
            copy->reserve(mConfig.limits.maximumInputPoints);
            if (copy->capacity()>mConfig.limits.maximumInputPoints) { mStorageFailed=true; emit updated(); return; }
            copy->assign(mHistory->begin(),mHistory->end()); mHistory=std::move(copy);
        }
        XcOptimization::Point p; p.latitudeDegrees=o.latitudeDegrees; p.longitudeDegrees=o.longitudeDegrees;
        p.timeMs=o.fixSequenceTimeMs; p.id=o.observationId;
        if (mPendingBreak && !mHistory->empty()) p.breakBefore=XcOptimization::BreakBefore::Outage;
        mHistory->push_back(p); mHistoryReceiptMs=o.source.receivedAtMs; mPendingBreak=false; ++mRevision;
    } catch (const std::bad_alloc &) { mStorageFailed=true; }
    emit updated();
}
void LiveXcSession::invalidate(quint64 source) {
    if (!mInitialized) return;
    mEpoch.source=source; mEpoch.flight=0; mState=State::Invalidated;
    mTimer.stop(); mJobs.activate(mEpoch);
    mHistory.reset(); mBest=XcOptimization::Route(); mLast=LiveXcCompletion();
    mTakeoffMs=mLandingMs=mPublishedMs=mHistoryReceiptMs=-1; mGpsAvailable=false;
    // Logical fencing is immediate; no false worker-quiescence acknowledgement.
    emit updated();
}
void LiveXcSession::tick() {
    if (!live() || mState!=State::Flying) return;
    if (mLastReceiptMs>=0 && mRouter->nowMs()-mLastReceiptMs>mConfig.outageAfterMs) {
        mPendingBreak=true; mGpsAvailable=false; mHadOutage=true;
    }
    if (mRevision!=mSubmittedRevision) requestOptimization();
    emit updated();
}
LiveXcSnapshot LiveXcSession::snapshot() const {
    Q_ASSERT(QThread::currentThread()==thread());
    LiveXcSnapshot s; s.epoch=mEpoch; s.revision=mRevision; s.points=mHistory;
    s.scoring=mConfig.scoring; s.limits=mConfig.limits; s.incumbent=mBest;
    s.inputReceiptCutoffMs=mHistoryReceiptMs;
    s.final=mState==State::Landed; s.inputExhausted=mInputExhausted; return s;
}
bool LiveXcSession::requestOptimization() {
    Q_ASSERT(QThread::currentThread()==thread());
    if (!live() || mRouter->publicationActive() || !mHistory
        || (mState!=State::Flying && mState!=State::Landed) || (mState==State::Landed && mFinalRequested)) return false;
    if (!mJobs.submit(snapshot())) { mSubmissionFailed=true; return false; }
    mSubmissionFailed=false;
    if (mState==State::Landed) mFinalRequested=true;
    mSubmittedRevision=mRevision; return true;
}
bool LiveXcSession::acceptResult(const LiveXcCompletion &r) {
    Q_ASSERT(QThread::currentThread()==thread());
    if (!live() || !mHistory || r.epoch!=mEpoch || r.revision>mRevision
        || r.revision<mLast.revision || r.inputPoints>mHistory->size()
        || (mState!=State::Flying && mState!=State::Landed)
        || r.final!=(mState==State::Landed)) return false;
    if (!r.failed) {
        const auto &v=r.calculation;
        if (v.scoringPolicyVersion!=mConfig.scoring.version || v.eligibilityPolicyVersion!=1
            || v.inputPoints!=r.inputPoints) return false;
        if (v.hasObservationCutoff && (!r.inputPoints
            || v.observationCutoffId!=(*mHistory)[r.inputPoints-1].id
            || v.observationCutoffMs!=(*mHistory)[r.inputPoints-1].timeMs)) return false;
        // Frozen policy, immutable qualified prefix, append-only future breaks,
        // and disabled retroactive speed quarantine preserve earlier witnesses.
        if (XcOptimization::betterRoute(v.winner,mBest)) mBest=v.winner;
    }
    mLast=r; mPublishedMs=monotonicNow(); emit updated(); return true;
}
LiveXcSession::Value LiveXcSession::value() const {
    Q_ASSERT(QThread::currentThread()==thread());
    Value v; const qint64 now=monotonicNow();
    v.state=mState; v.epoch=mEpoch; v.route=mBest; v.lastAttempt=mLast;
    v.historyPoints=mHistory ? mHistory->size() : 0;
    v.historyCapacityBytes=mHistory ? mHistory->capacity()*sizeof(XcOptimization::Point) : 0;
    v.revision=mRevision; v.resultRevision=mLast.revision; v.latestObservationId=mLatestObservation;
    v.rejectedPositions=mRejected; v.inputExhausted=mInputExhausted; v.storageFailed=mStorageFailed;
    v.clockFailed=mClockFailed; v.hadOutage=mHadOutage; v.calculationFailed=mLast.failed || mSubmissionFailed;
    const bool valid=live() && (mState==State::Flying || mState==State::Landed);
    if (valid && !mClockFailed && mTakeoffMs>=0)
        v.elapsedFlightMs=(mState==State::Landed ? mLandingMs : now)-mTakeoffMs;
    v.gpsAvailable=valid && mGpsAvailable && mLastReceiptMs>=0
        && (mState==State::Landed || mRouter->nowMs()-mLastReceiptMs<=mConfig.outageAfterMs);
    v.finalResult=valid && mState==State::Landed && mLast.final;
    v.stale=!valid || mLast.revision!=mRevision || !v.gpsAvailable || mInputExhausted || mStorageFailed
        || mLast.failed || mSubmissionFailed || mLast.calculation.completeness==XcOptimization::Completeness::Rejected
        || mLast.calculation.completeness==XcOptimization::Completeness::Interrupted;
    if (mPublishedMs>=0 && now>=mPublishedMs) v.resultAgeMs=now-mPublishedMs;
    if (valid && mLast.inputReceiptCutoffMs>=0)
        v.inputAgeMs=mRouter->nowMs()-mLast.inputReceiptCutoffMs;
    v.available=valid && mBest.available && v.elapsedFlightMs>0;
    if (v.available) v.metersPerSecond=mBest.scoringDistanceMeters/(double(v.elapsedFlightMs)/1000);
    return v;
}
void LiveXcSession::shutdown() {
    Q_ASSERT(QThread::currentThread()==thread());
    if (mState==State::Shutdown) return;
    mInitialized=false; mState=State::Shutdown; mTimer.stop(); mEpoch.flight=0;
    mJobs.shutdown(); mHistory.reset(); mBest=XcOptimization::Route();
}
