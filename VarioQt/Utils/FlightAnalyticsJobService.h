#ifndef FLIGHTANALYTICSJOBSERVICE_H
#define FLIGHTANALYTICSJOBSERVICE_H

#include "FlightAnalytics.h"
#include <QObject>
#include <QPointer>
#include <functional>
#include <memory>

class FlightAnalyticsJobWorker;

// All service methods and completions run on the application (GUI) thread.
// Only the owned calculator inputs/output cross into the private worker.
class FlightAnalyticsJobService : public QObject
{
public:
    using RequestId = quint64;
    using Completion = std::function<void(RequestId, FlightAnalytics::Result)>;
    using Calculator = std::function<FlightAnalytics::Result(
        const QString &, const FlightAnalytics::Policy &)>;
    enum class Status { Unknown, Waiting, Active, Abandoned };

    // Production instance is lazily created as an application-owned child.
    static FlightAnalyticsJobService &instance();
    // The injectable calculator supports deterministic host tests. Its captures
    // must outlive running work. A null parent means the application owns us.
    explicit FlightAnalyticsJobService(QObject *parent = nullptr,
        Calculator calculator = FlightAnalytics::calculate);
    ~FlightAnalyticsJobService() override;

    // Return 0 for shutdown, invalid context/callback or exhausted IDs.
    // Filename is resolved now; policy and callback are owned values.
    // Destroying observer cancels automatically. Its hide/close handler must
    // call cancel explicitly: this Qt Core service has no widget dependency.
    // Completion is observer-guarded, once only, on the GUI thread. Replaced or
    // canceled requests have no completion, including finished-but-undelivered work.
    RequestId submit(const QString &filename, QObject *observer, Completion completion,
        const FlightAnalytics::Policy &policy = FlightAnalytics::Policy());
    void cancel(RequestId requestId); // Never waits for running calculation.
    Status status(RequestId requestId) const;
    RequestId activeRequestId() const;
    RequestId pendingRequestId() const;
    bool isShuttingDown() const;

    // Terminal and idempotent. Only shutdown/destruction joins active work;
    // no worker operation depends on processing GUI callbacks to finish.
    void shutdown();

private:
    struct Request;
    void checkThread() const;
    void scheduleNext();
    void startNext();
    void workerFinished(FlightAnalyticsJobWorker *worker);

    const Calculator mCalculator;
    std::unique_ptr<Request> mActive, mPending;
    QPointer<FlightAnalyticsJobWorker> mWorker;
    RequestId mLastId = 0;
    bool mStopping = false;
    bool mStartScheduled = false;
};

#endif
