#include "FlightAnalyticsJobService.h"
#include <QCoreApplication>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <QThread>
#include <QTimer>
#include <exception>
#include <limits>
#include <utility>

class FlightAnalyticsJobWorker final : public QThread
{
public:
    FlightAnalyticsJobWorker(QString filename, const FlightAnalytics::Policy &policy,
                            FlightAnalyticsJobService::Calculator calculator, QObject *parent)
        : QThread(parent), mFilename(std::move(filename)), mPolicy(policy),
          mCalculator(std::move(calculator)) {}
    FlightAnalytics::Result result() const
    {
        QMutexLocker lock(&mResultMutex);
        return mResult;
    }
protected:
    void run() override
    {
        FlightAnalytics::Result result;
        try {
            result = mCalculator(mFilename, mPolicy);
        } catch (const std::exception &error) {
            result.filename = mFilename;
            result.error = QStringLiteral("Calculation failed: ") + QString::fromLocal8Bit(error.what());
        } catch (...) {
            result.filename = mFilename;
            result.error = QStringLiteral("Calculation failed: unknown exception");
        }
        QMutexLocker lock(&mResultMutex);
        mResult = std::move(result);
    }
private:
    const QString mFilename;
    const FlightAnalytics::Policy mPolicy;
    const FlightAnalyticsJobService::Calculator mCalculator;
    mutable QMutex mResultMutex;
    FlightAnalytics::Result mResult;
};

struct FlightAnalyticsJobService::Request
{
    Request(RequestId number, QString path, QObject *context, Completion callback,
            const FlightAnalytics::Policy &calculationPolicy)
        : id(number), filename(std::move(path)), observer(context),
          completion(std::move(callback)), policy(calculationPolicy) {}
    ~Request() { QObject::disconnect(destructionConnection); }
    const RequestId id;
    const QString filename;
    QPointer<QObject> observer;
    Completion completion;
    const FlightAnalytics::Policy policy;
    QMetaObject::Connection destructionConnection;
};

FlightAnalyticsJobService &FlightAnalyticsJobService::instance()
{
    Q_ASSERT(QCoreApplication::instance());
    Q_ASSERT(QThread::currentThread() == QCoreApplication::instance()->thread());
    static QPointer<FlightAnalyticsJobService> service;
    if (!service) service = new FlightAnalyticsJobService;
    return *service;
}

FlightAnalyticsJobService::FlightAnalyticsJobService(QObject *parent, Calculator calculator)
    : QObject(parent ? parent : QCoreApplication::instance()), mCalculator(std::move(calculator))
{
    Q_ASSERT(QCoreApplication::instance());
    Q_ASSERT(thread() == QCoreApplication::instance()->thread());
    Q_ASSERT(mCalculator);
    checkThread();
    connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit,
            this, &FlightAnalyticsJobService::shutdown);
}

FlightAnalyticsJobService::~FlightAnalyticsJobService() { shutdown(); }

void FlightAnalyticsJobService::checkThread() const
{
    Q_ASSERT(QThread::currentThread() == thread());
}

FlightAnalyticsJobService::RequestId FlightAnalyticsJobService::submit(const QString &filename,
    QObject *observer, Completion completion, const FlightAnalytics::Policy &policy)
{
    checkThread();
    if (mStopping || !observer || observer->thread() != thread() || !completion
            || filename.isEmpty() || mLastId == std::numeric_limits<RequestId>::max()) return 0;
    const RequestId id = ++mLastId;
    std::unique_ptr<Request> request(new Request(id, QFileInfo(filename).absoluteFilePath(),
                                               observer, std::move(completion), policy));
    request->destructionConnection = connect(observer, &QObject::destroyed, this,
                                            [this, id]() { cancel(id); });
    auto retired = std::move(mPending);
    mPending = std::move(request);
    scheduleNext();
    // Retired captures may destroy us or submit again. Release them only after
    // scheduling/state updates, with no subsequent access to this service.
    return id;
}

void FlightAnalyticsJobService::cancel(RequestId id)
{
    checkThread();
    if (mPending && mPending->id == id) {
        auto retired = std::move(mPending);
        return; // Capture cleanup may destroy this service.
    }
    if (mActive && mActive->id == id) {
        disconnect(mActive->destructionConnection);
        mActive->observer.clear();
        Completion retired;
        retired.swap(mActive->completion);
        // Retire outside the Request: cleanup may destroy it along with us.
    }
}

FlightAnalyticsJobService::Status FlightAnalyticsJobService::status(RequestId id) const
{
    checkThread();
    if (mPending && mPending->id == id) return Status::Waiting;
    if (mActive && mActive->id == id)
        return mActive->observer && mActive->completion ? Status::Active : Status::Abandoned;
    return Status::Unknown;
}

FlightAnalyticsJobService::RequestId FlightAnalyticsJobService::activeRequestId() const
{
    checkThread();
    return mActive ? mActive->id : 0;
}

FlightAnalyticsJobService::RequestId FlightAnalyticsJobService::pendingRequestId() const
{
    checkThread();
    return mPending ? mPending->id : 0;
}

bool FlightAnalyticsJobService::isShuttingDown() const { checkThread(); return mStopping; }

void FlightAnalyticsJobService::scheduleNext()
{
    if (mStopping || mWorker || mStartScheduled || !mPending) return;
    mStartScheduled = true;
    // submit returns its ID before any calculation or callback can begin.
    QTimer::singleShot(0, this, [this]() { mStartScheduled = false; startNext(); });
}

void FlightAnalyticsJobService::startNext()
{
    checkThread();
    if (mStopping || mWorker || !mPending) return;
    mActive = std::move(mPending);
    if (!mActive->observer) { mActive.reset(); return; }
    auto *worker = new FlightAnalyticsJobWorker(mActive->filename, mActive->policy, mCalculator, this);
    mWorker = worker;
    const QPointer<FlightAnalyticsJobWorker> guard(worker);
    connect(worker, &QThread::finished, this, [this, guard]() {
        if (!mStopping && guard && mWorker == guard) workerFinished(guard.data());
    }, Qt::QueuedConnection);
    worker->start();
}

void FlightAnalyticsJobService::workerFinished(FlightAnalyticsJobWorker *worker)
{
    checkThread();
    // Keep the request/ID guard through this queued finish handler. cancel or
    // observer destruction before delivery removes completion eligibility.
    auto request = std::move(mActive);
    mWorker.clear();
    worker->deleteLater();
    scheduleNext();
    if (request && request->observer && request->completion) {
        auto result = worker->result();
        auto completion = std::move(request->completion);
        // No service access afterward: a callback may destroy the observer or
        // service, cancel pending work, submit again or enter a nested event loop.
        completion(request->id, std::move(result));
    }
}

void FlightAnalyticsJobService::shutdown()
{
    checkThread();
    if (mStopping) return;
    mStopping = true;
    auto pending = std::move(mPending);
    auto active = std::move(mActive);
    std::unique_ptr<FlightAnalyticsJobWorker> worker(mWorker.data());
    mWorker.clear();
    if (worker) worker->setParent(nullptr);
    if (active) {
        disconnect(active->destructionConnection);
        active->observer.clear();
    }
    // All service state is now terminal and the worker has local ownership.
    // Capture cleanup may delete the service; do not access it from here on.
    pending.reset();
    if (active) active->completion = Completion();
    // Calculator completion needs no GUI callbacks. Reentrant service
    // destruction cannot delete this detached worker while it is running.
    if (worker) worker->wait();
}
