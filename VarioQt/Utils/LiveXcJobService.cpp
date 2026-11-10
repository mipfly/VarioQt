#include "LiveXcJobService.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QMutex>
#include <QMutexLocker>
#include <QThread>
#include <QTimer>
#include <atomic>
#include <limits>
#include <utility>

namespace {
// Exactly one winner: run() enters, or the owner expires startup. A late
// accepted OS thread must not compute after expiry. This is not an OS deadline.
enum class Startup { Pending, Entered, Aborted };
bool cancelled(void *flag) { return static_cast<std::atomic<bool> *>(flag)->load(); }
XcOptimization::Result calculate(const LiveXcSnapshot &s, XcOptimization::Cancellation c) {
    return XcOptimization::optimize(s.points->data(),s.points->size(),s.scoring,
        XcOptimization::EligibilityPolicy(),s.limits,c,&s.incumbent);
}
}
class LiveXcWorker final : public QThread {
public:
    LiveXcWorker(LiveXcSnapshot snapshot, quint64 id, LiveXcJobService::Calculator calculator,
                 std::shared_ptr<std::atomic<bool>> stop,
                 std::shared_ptr<std::atomic<Startup>> startup, QObject *parent)
        : QThread(parent), mSnapshot(std::move(snapshot)), mId(id),
          mCalculator(std::move(calculator)), mStop(std::move(stop)), mStartup(std::move(startup)) {}
    LiveXcCompletion result() const { QMutexLocker lock(&mMutex); return mResult; }
protected:
    void run() override {
        Startup expected=Startup::Pending;
        const bool entered=mStartup->compare_exchange_strong(expected,Startup::Entered);
        QElapsedTimer timer; timer.start();
        LiveXcCompletion r; r.epoch=mSnapshot.epoch; r.request=mId; r.revision=mSnapshot.revision;
        r.final=mSnapshot.final; r.inputExhausted=mSnapshot.inputExhausted;
        r.inputReceiptCutoffMs=mSnapshot.inputReceiptCutoffMs;
        r.inputPoints=mSnapshot.points->size();
        r.snapshotPayloadBytes=mSnapshot.points->capacity()*sizeof(XcOptimization::Point);
        XcOptimization::Cancellation c; c.requested=cancelled; c.context=mStop.get();
        if (entered) {
            try { r.calculation=mCalculator(mSnapshot,c); }
            catch (...) { r.failed=true; }
        } else { r.failed=true; r.startupFailed=true; }
        r.workerElapsedMs=timer.elapsed();
        mSnapshot.points.reset(); // release input before queued delivery/new worker
        QMutexLocker lock(&mMutex); mResult=std::move(r);
    }
private:
    LiveXcSnapshot mSnapshot;
    const quint64 mId;
    const LiveXcJobService::Calculator mCalculator;
    const std::shared_ptr<std::atomic<bool>> mStop;
    const std::shared_ptr<std::atomic<Startup>> mStartup;
    mutable QMutex mMutex;
    LiveXcCompletion mResult;
};
struct LiveXcJobService::Request {
    quint64 id=0;
    LiveXcSnapshot snapshot;
    std::shared_ptr<std::atomic<bool>> stop;
    std::shared_ptr<std::atomic<Startup>> startup;
    bool superseded=false, startupFailed=false;
};
LiveXcJobService::LiveXcJobService(QObject *parent, Calculator calculator)
    : QObject(parent), mCalculator(calculator ? std::move(calculator) : Calculator(calculate)), mStartupTimer(this) {
    mStartupTimer.setSingleShot(true);
    mStartupTimer.setTimerType(Qt::PreciseTimer);
    mStartupTimer.setInterval(1000);
    connect(&mStartupTimer,&QTimer::timeout,this,&LiveXcJobService::checkStartup);
    qRegisterMetaType<LiveXcCompletion>();
    if (QCoreApplication::instance()) connect(QCoreApplication::instance(),&QCoreApplication::aboutToQuit,
                                            this,&LiveXcJobService::shutdown);
}
LiveXcJobService::~LiveXcJobService() { shutdown(); }
bool LiveXcJobService::initialize() {
    if (QThread::currentThread()!=thread() || !QCoreApplication::instance()
        || thread()!=QCoreApplication::instance()->thread() || mStopping || mEnabled) return false;
    mEnabled=true; return true;
}
bool LiveXcJobService::validLimits(const XcOptimization::Limits &l) {
    const XcOptimization::Limits d;
    return l.maximumInputPoints>=2 && l.maximumInputPoints<=d.maximumInputPoints
        && l.maximumCandidates>=2 && l.maximumCandidates<=d.maximumCandidates
        && l.maximumMemoryBytes<=d.maximumMemoryBytes && l.maximumOperations<=d.maximumOperations
        && l.maximumGeometryEvaluations<=d.maximumGeometryEvaluations
        && l.maximumTriangleEvaluations<=d.maximumTriangleEvaluations
        && l.triangleSolver==XcOptimization::TriangleSolver::GapTable;
}
void LiveXcJobService::activate(LiveXcEpoch epoch) {
    Q_ASSERT(QThread::currentThread()==thread());
    if (epoch!=mEpoch) mConsecutiveStartupFailures=0;
    mEpoch=epoch; cancel();
}
void LiveXcJobService::cancel() {
    Q_ASSERT(QThread::currentThread()==thread());
    mLatest=0; auto retired=std::move(mPending);
    if (mActive) {
        if (!mActive->superseded) ++mCounters.superseded;
        mActive->superseded=true; mActive->stop->store(true);
    }
}
quint64 LiveXcJobService::submit(LiveXcSnapshot snapshot) {
    Q_ASSERT(QThread::currentThread()==thread());
    if (!mEnabled || mStopping || mQuiescence.held || startupBlocked() || !snapshot.epoch.flight || snapshot.epoch!=mEpoch || !snapshot.points
        || !validLimits(snapshot.limits) || snapshot.points->size()>snapshot.limits.maximumInputPoints
        || snapshot.points->capacity()>snapshot.limits.maximumInputPoints
        || mLastId==std::numeric_limits<quint64>::max()) return 0;
    try {
        std::unique_ptr<Request> request(new Request);
        request->id=++mLastId; request->snapshot=std::move(snapshot);
        request->stop=std::make_shared<std::atomic<bool>>(false);
        request->startup=std::make_shared<std::atomic<Startup>>(Startup::Pending);
        if (mPending) ++mCounters.replaced;
        auto retired=std::move(mPending);
        mLatest=request->id; mPending=std::move(request);
        if (mActive) {
            if (!mActive->superseded) ++mCounters.superseded;
            mActive->superseded=true; mActive->stop->store(true);
        }
        schedule(); return mLatest;
    } catch (const std::bad_alloc &) { return 0; }
}
void LiveXcJobService::schedule() {
    if (!mEnabled || mStopping || mWorker || !mPending || mScheduled) return;
    mScheduled=true;
    QTimer::singleShot(0,this,[this] {
        const QPointer<LiveXcJobService> alive(this);
        mScheduled=false; start();
        if (alive && mQuiescence.held) emit quiescenceChanged();
    });
}
void LiveXcJobService::start() {
    if (mStopping || mQuiescence.held || mWorker || !mPending) return;
    mActive=std::move(mPending);
    // Already accepted latest pending input receives an explicit failure, not
    // silent abandonment, when the second refusal trips the epoch breaker.
    if (startupBlocked()) { complete(failedAttempt(true)); return; }
    LiveXcWorker *worker=nullptr;
    try { worker=new LiveXcWorker(mActive->snapshot,mActive->id,mCalculator,mActive->stop,mActive->startup,this); }
    catch (const std::bad_alloc &) {
        complete(failedAttempt(false)); return;
    }
    mWorker=worker; ++mCounters.started;
    const QPointer<LiveXcWorker> guard(worker);
    connect(worker,&QThread::finished,this,[this,guard] {
        if (!mStopping && guard && mWorker==guard) finished(guard.data());
    },Qt::QueuedConnection);
    mNativeExitUnverified=true; // Qt5 has no reliable native-exit ACK here
    mStartupTimer.start(); worker->start();
}
void LiveXcJobService::checkStartup() {
    if (!mWorker || !mActive) return;
    Startup expected=Startup::Pending;
    if (!mActive->startup->compare_exchange_strong(expected,Startup::Aborted)) {
        if (expected==Startup::Entered && mActive->snapshot.epoch==mEpoch) mConsecutiveStartupFailures=0;
        return;
    }
    mActive->startupFailed=true; mActive->stop->store(true); ++mCounters.startupFailures;
    if (mActive->snapshot.epoch==mEpoch) ++mConsecutiveStartupFailures;
    // wait(0) never waits for normal startup. True confirms that deletion is
    // safe (never started or fully joined). Otherwise retain the one occupied
    // slot until finished; the aborted gate prevents a late calculation.
    if (mWorker->wait(0)) finished(mWorker.data(),true);
}
LiveXcCompletion LiveXcJobService::failedAttempt(bool startup) const {
    const auto &s=mActive->snapshot;
    LiveXcCompletion r; r.failed=true; r.startupFailed=startup; r.epoch=s.epoch;
    r.request=mActive->id; r.revision=s.revision; r.inputPoints=s.points->size();
    r.snapshotPayloadBytes=s.points->capacity()*sizeof(XcOptimization::Point);
    r.final=s.final; r.inputExhausted=s.inputExhausted; r.inputReceiptCutoffMs=s.inputReceiptCutoffMs;
    return r;
}
void LiveXcJobService::finished(LiveXcWorker *worker, bool joined) {
    // This callback establishes work/result completion only. Qt5 may report
    // wait(0) success before native TLS cleanup; it cannot satisfy the full
    // source-quiescence barrier. Preserve the existing LIVE delivery lifecycle.
    mStartupTimer.stop();
    auto result=mActive->startupFailed ? failedAttempt(true) : worker->result();
    if (!mActive->startupFailed && mActive->snapshot.epoch==mEpoch) mConsecutiveStartupFailures=0;
    mWorker.clear();
    const QPointer<LiveXcJobService> alive(this);
    if (joined) { disconnect(worker,nullptr,this,nullptr); delete worker; }
    else worker->deleteLater();
    if (!alive) return;
    complete(std::move(result));
    if (alive && mQuiescence.held) emit quiescenceChanged();
}
void LiveXcJobService::complete(LiveXcCompletion result) {
    const bool deliver=mActive && mActive->id==mLatest && mActive->snapshot.epoch==mEpoch
        && !mActive->superseded && !mStopping;
    auto retired=std::move(mActive);
    if (deliver) ++mCounters.delivered; else ++mCounters.discarded;
    schedule();
    const QPointer<LiveXcJobService> alive(this); retired.reset();
    if (!alive) return;
    // Direct observers may destroy this service or process nested events.
    if (deliver && result.request==mLatest && result.epoch==mEpoch && !mStopping)
        emit resultReady(std::move(result));
}
void LiveXcJobService::shutdown() {
    Q_ASSERT(QThread::currentThread()==thread());
    if (mStopping) return;
    mStopping=true; mEnabled=false; mLatest=0;
    mStartupTimer.stop();
    auto pending=std::move(mPending); auto active=std::move(mActive);
    if (active) {
        active->stop->store(true);
        Startup expected=Startup::Pending;
        active->startup->compare_exchange_strong(expected,Startup::Aborted);
    }
    std::unique_ptr<LiveXcWorker> worker(mWorker.data()); mWorker.clear();
    if (worker) { worker->setParent(nullptr); disconnect(worker.get(),nullptr,this,nullptr); }
    pending.reset(); active.reset();
    // Worker owns its cancellation flag/input and never needs owner callbacks.
    if (worker) worker->wait();
}

bool LiveXcJobService::requestQuiescence(quint64 request) {
    Q_ASSERT(QThread::currentThread()==thread());
    if (!request || mStopping || request < mQuiescence.request) return false;
    if (request == mQuiescence.request) return mQuiescence.held && mQuiescence.epoch == mEpoch;
    mQuiescence.request=request; mQuiescence.epoch=mEpoch; mQuiescence.held=true;
    cancel();
    emit quiescenceChanged();
    return true;
}
LiveXcJobService::Quiescence LiveXcJobService::quiescence() const {
    Q_ASSERT(QThread::currentThread()==thread());
    auto q=mQuiescence;
    q.workComplete=q.held && !mWorker && !mActive && !mPending && !mScheduled;
    q.nativeExitVerified=!mNativeExitUnverified;
    q.complete=q.workComplete && q.nativeExitVerified;
    return q;
}
bool LiveXcJobService::releaseQuiescence(quint64 request) {
    Q_ASSERT(QThread::currentThread()==thread());
    const auto q=quiescence();
    if (!request || request!=q.request || !q.complete || q.epoch!=mEpoch || mStopping) return false;
    mQuiescence.held=false;
    return true;
}
