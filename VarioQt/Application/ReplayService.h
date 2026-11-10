#ifndef REPLAYSERVICE_H
#define REPLAYSERVICE_H
#include "Replay/PlaybackScheduler.h"
#include "Avionics/SourceTransitionCoordinator.h"
#include <QTimer>
#include <atomic>
#include <QThread>

class ReplayLoadJob;
// No singleton/startup registration. One owner-thread instance, one load worker.
// The supplied coordinator must own the supplied router. Production is an explicit
// future-integration opt-in, never selected by application startup in this stage.
// IsolatedTestOnly retains its deliberately withheld exit acknowledgement.
class ReplayService : public QObject {
    Q_OBJECT
public:
    enum class Capability { Disabled, IsolatedTestOnly, Production
#ifdef VARIOQT_DESKTOP_IGC
        , DesktopDevelopment
#endif
    };
    enum class State { Idle, Loading, Ready, Entering, Playing, Paused, Ended,
                       Stopping, WaitingForLive, Error };
    enum class Error { None, Path, Open, Identity, Nonregular, Changed, Canceled,
                       Reader, NoValidFix, Capability, Transition, Publication };
    struct LoadResult {
        Error error = Error::None;
        QString detail; // <=512 UTF-16 units (therefore <=512 Unicode scalars)
        PlaybackScheduler::Snapshot snapshot;
        bool ok() const { return error == Error::None && bool(snapshot); }
    };
    // Synchronous worker operation, also directly testable; never used by play/tick.
    static LoadResult loadRecording(const QString &path,
                                    const std::function<bool()> &canceled = {});
    explicit ReplayService(FlightDataRouter &router, SourceTransitionCoordinator &coordinator,
                           Capability capability = Capability::Disabled, QObject *parent = nullptr);
    // Owner-thread lifecycle hook: cancel, join and delete the worker explicitly.
    // Call before event-loop exit; destructor also calls it defensively. No forced
    // termination or hard latency guarantee for a blocked kernel filesystem read.
    bool shutdown(); // idempotent; terminal for this service instance
    ~ReplayService() override;
    bool load(const QString &path); // latest request replaces pending intent after retirement
    bool play();
    bool pause();
    bool resume();
    void stop();
    bool increaseRate();
    bool decreaseRate();
#ifdef VARIOQT_DESKTOP_IGC
    // Native developer selection only; no production capability is granted.
    bool setDesktopRate(int rate);
#endif
    int rate() const {
#ifdef VARIOQT_DESKTOP_IGC
        if (mDesktopCapability) return mDesktopRate;
#endif
        return mScheduler.rate();
    }
    QString preparedPath() const { return mPreparedPath; }
    // Read-only checks for a future caller's captured file and deferred EntryCheck.
    // These are current local facts, not an eligibility ticket or flight policy.
    bool preparedForEntry(const QString &path) const;
    bool entryIntentValid() const;
    bool isShutdown() const { return mShutdown; }
    State state() const { return mState; }
    Error error() const { return mError; }
    QString detail() const { return mDetail; }
    PlaybackScheduler::Snapshot snapshot() const { return mSnapshot; }
    int committedCount() const { return mScheduler.committedCount(); }
    qint64 committedTimeMs() const { return mScheduler.committedTimeMs(); }
    qint64 elapsedMs() const { return mScheduler.elapsedMs(); }
    bool workerActive() const { return bool(mJob); }
signals:
    // Queued/coalesced on the owner loop; read getters for current state/rate/error.
    // No synchronous UI callbacks inside publication/transition mutation.
    void statusChanged();
private:
    void configurePlatformPlayback(Capability capability, bool matching, FlightDataRouter &router);
    bool platformNoDataReady() const;
    bool platformFixedRates() const;
    bool applyPlatformRate();
    void notifyStatus();
    bool stepRate(bool increase);
    bool ownerThread() const;
    bool live() const;
    void startLoad();
    void tick();
    void observeCommit();
    void retireReplayWork();
    void fail(Error error, const QString &detail);
    QPointer<FlightDataRouter> mRouter;
    QPointer<SourceTransitionCoordinator> mCoordinator;
    QTimer mTimer;
    PlaybackScheduler mScheduler;
    PlaybackScheduler::Snapshot mSnapshot;
    std::shared_ptr<ReplayLoadJob> mJob;
    QPointer<QThread> mWorker;
    QString mPendingPath, mPreparedPath, mDetail;
    State mState = State::Idle;
    Error mError = Error::None;
    quint64 mExpectedGeneration = 0, mPreparedGeneration = 0;
#ifdef VARIOQT_DESKTOP_IGC
    bool mDesktopCapability = false;
    int mDesktopRate = 1;
#endif
    bool mProduction = false, mShutdown = false, mStatusScheduled = false;
    bool mOwnReplay = false, mIsolated = false, mWantPlay = false, mWantStop = false, mTicking = false;
};
#endif
