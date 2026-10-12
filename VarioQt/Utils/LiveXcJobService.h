#ifndef LIVEXCJOBSERVICE_H
#define LIVEXCJOBSERVICE_H
#include "XcOptimization.h"
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <functional>
#include <memory>
#include <vector>

struct LiveXcEpoch {
    quint64 source = 0, flight = 0;
    bool operator==(const LiveXcEpoch &b) const { return source==b.source && flight==b.flight; }
    bool operator!=(const LiveXcEpoch &b) const { return !(*this==b); }
};
struct LiveXcSnapshot {
    LiveXcEpoch epoch;
    quint64 revision = 0;
    qint64 inputReceiptCutoffMs = -1; // router monotonic domain, distinct from GGA point time
    // Producers must relinquish mutable aliases. LiveXcSession uses copy-on-write.
    std::shared_ptr<const std::vector<XcOptimization::Point>> points;
    XcOptimization::ScoringPolicy scoring;
    XcOptimization::Limits limits;
    XcOptimization::Route incumbent;
    bool final = false, inputExhausted = false;
};
struct LiveXcCompletion {
    LiveXcEpoch epoch;
    quint64 request = 0, revision = 0;
    std::size_t inputPoints = 0, snapshotPayloadBytes = 0;
    bool final = false, inputExhausted = false, failed = false;
    bool startupFailed = false; // unconfirmed start or startup circuit breaker
    qint64 workerElapsedMs = 0; // incidental execution observation, no deadline guarantee
    qint64 inputReceiptCutoffMs = -1;
    XcOptimization::Result calculation;
};
Q_DECLARE_METATYPE(LiveXcCompletion)
class LiveXcWorker;

// Owner/application-thread facade. One active worker, one latest pending value.
// Workers use only owned immutable values; normal supersession never joins.
// Startup has a 1000-ms entry grace, not a guarantee of OS scheduling. No
// failed request is automatically retried. Two consecutive unconfirmed starts
// block dispatch until a different source/flight epoch is explicitly activated;
// a confirmed entry resets the consecutive count. Already accepted latest
// pending input receives a failed completion if the breaker blocks it.
class LiveXcJobService : public QObject {
    Q_OBJECT
public:
    // Injected calculators must own their captures, honor cancellation and use
    // no mutable session/QObject state. Production always uses the pure kernel.
    using Calculator = std::function<XcOptimization::Result(const LiveXcSnapshot &, XcOptimization::Cancellation)>;
    struct Counters {
        quint64 started=0, superseded=0, replaced=0, discarded=0, delivered=0;
        quint64 startupFailures=0; // started counts dispatch attempts, not OS confirmation
    };
    explicit LiveXcJobService(QObject *parent=nullptr, Calculator calculator=Calculator());
    ~LiveXcJobService() override;
    bool initialize(); // disabled before explicit initialization; shutdown is terminal
    void activate(LiveXcEpoch epoch); // a DIFFERENT epoch also resets the startup breaker
    quint64 submit(LiveXcSnapshot snapshot); // 0 = disabled/invalid/allocation failure
    void cancel();
    void shutdown(); // cancellation + deterministic join; needs no owner-loop work
    bool active() const { return !mWorker.isNull(); } // occupied slot, including unconfirmed startup/retirement
    bool startupBlocked() const { return mConsecutiveStartupFailures>=2; }
    bool pending() const { return bool(mPending); }
    bool stopping() const { return mStopping; }
    Counters counters() const { return mCounters; } // owner-thread queries
    static bool validLimits(const XcOptimization::Limits &);
signals:
    void resultReady(LiveXcCompletion result);
private:
    struct Request;
    void schedule();
    void start();
    void checkStartup();
    LiveXcCompletion failedAttempt(bool startup) const;
    void complete(LiveXcCompletion);
    void finished(LiveXcWorker *, bool joined=false);
    const Calculator mCalculator;
    std::unique_ptr<Request> mActive, mPending;
    QPointer<LiveXcWorker> mWorker;
    LiveXcEpoch mEpoch;
    QTimer mStartupTimer;
    Counters mCounters;
    unsigned mConsecutiveStartupFailures=0;
    quint64 mLastId=0, mLatest=0;
    bool mEnabled=false, mStopping=false, mScheduled=false;
};
#endif
