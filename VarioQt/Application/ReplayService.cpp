#include "ReplayService.h"
#include <QFile>
#include <QFileInfo>
#include <QThread>
#ifndef Q_OS_WIN
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#endif
#include <limits>

namespace {
using Error = ReplayService::Error;
ReplayService::LoadResult loadFailure(Error error, const QString &detail = {}) {
    ReplayService::LoadResult r; r.error = error; r.detail = detail.left(512); return r;
}
#ifndef Q_OS_WIN
bool sameObject(const struct stat &a, const struct stat &b) {
    return a.st_dev == b.st_dev && a.st_ino == b.st_ino;
}
bool unchanged(const struct stat &a, const struct stat &b) {
    return sameObject(a,b) && a.st_size == b.st_size
        && a.st_mtim.tv_sec == b.st_mtim.tv_sec && a.st_mtim.tv_nsec == b.st_mtim.tv_nsec
        && a.st_ctim.tv_sec == b.st_ctim.tv_sec && a.st_ctim.tv_nsec == b.st_ctim.tv_nsec;
}
#endif
}
ReplayService::LoadResult ReplayService::loadRecording(const QString &path,
                                                    const std::function<bool()> &canceled) {
    if (path.size() > 4096) return loadFailure(Error::Path);
    const QByteArray bytes = QFile::encodeName(path);
    if (path.isEmpty() || path.contains(QChar(0)) || bytes.size() > 4096)
        return loadFailure(Error::Path);
    if (canceled && canceled()) return loadFailure(Error::Canceled);
    QFile file;
#ifdef Q_OS_WIN
    const QFileInfo fi(path);
    if (!fi.exists()) return loadFailure(Error::Open);
    if (fi.isSymLink() || !fi.isFile()) return loadFailure(Error::Nonregular);
    file.setFileName(path);
    if (!file.open(QIODevice::ReadOnly)) return loadFailure(Error::Open);
#else
    struct stat before, opened, after;
    if (::lstat(bytes.constData(), &before)) return loadFailure(Error::Open);
    if (!S_ISREG(before.st_mode)) return loadFailure(Error::Nonregular);
    const int fd = ::open(bytes.constData(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) return loadFailure(Error::Open);
    if (::fstat(fd, &opened) || !S_ISREG(opened.st_mode) || !unchanged(before,opened)) {
        ::close(fd); return loadFailure(Error::Identity);
    }
    if (!file.open(fd,QIODevice::ReadOnly,QFileDevice::AutoCloseHandle)) {
        ::close(fd); return loadFailure(Error::Open);
    }
#endif
    IgcReplayReader::Limits limits;
    limits.maxInputBytes = 4*1024*1024; limits.maxRawRecords = 25000; limits.maxExtensions = 4;
    bool wasCanceled = false;
    const auto cancel = [&] {
        if (canceled && canceled()) wasCanceled = true;
        return wasCanceled;
    };
    auto recording = IgcReplayReader::readOpenFile(file,limits,cancel);
    if (cancel()) return loadFailure(Error::Canceled);
#ifndef Q_OS_WIN
    if (::fstat(file.handle(), &after) || !unchanged(opened,after)) return loadFailure(Error::Changed);
#endif
    if (!recording.ok) return loadFailure(Error::Reader,recording.error);
    bool valid = false;
    for (const auto &sample : recording.samples) {
        if (cancel()) return loadFailure(Error::Canceled);
        if (sample.validity() == IgcReplaySample::FixValidity::Valid) { valid = true; break; }
    }
    if (!valid) return loadFailure(Error::NoValidFix);
    LoadResult result;
    result.snapshot = std::make_shared<const IgcReplayReader::Result>(std::move(recording));
    return result;
}

// Worker owns mutable storage until retirement (normal deferred delete or explicit join).
// The owner may disappear; shared job state contains no service/model pointer.
class ReplayLoadJob {
public:
    QString path;
    std::atomic<bool> canceled{false}, retired{false};
    ReplayService::LoadResult result;
};
class ReplayLoadWorker : public QThread {
public:
    explicit ReplayLoadWorker(std::shared_ptr<ReplayLoadJob> job, QObject *owner)
        : QThread(owner), mJob(std::move(job)) {}
    void run() override {
        mJob->result = ReplayService::loadRecording(mJob->path,[this] { return mJob->canceled.load(); });
    }
private:
    std::shared_ptr<ReplayLoadJob> mJob;
};
ReplayService::ReplayService(FlightDataRouter &router, SourceTransitionCoordinator &coordinator,
                             Capability capability, QObject *parent)
    : QObject(parent), mRouter(&router), mCoordinator(&coordinator), mTimer(this) {
    mTimer.setInterval(20);
    connect(&mTimer,&QTimer::timeout,this,[this] { tick(); });
    connect(&router,&FlightDataRouter::publicationUnwound,this,[this] { observeCommit(); });
    const bool matching = ownerThread() && coordinator.thread() == thread()
        && router.coordinates(&coordinator);
    mIsolated = matching && capability == Capability::IsolatedTestOnly
        && router.replayCapability() == FlightDataRouter::ReplayPublication::IsolatedTestOnly;
    mProduction = matching && capability == Capability::Production
        && router.replayCapability() == FlightDataRouter::ReplayPublication::Production;
    configurePlatformPlayback(capability, matching, router);
    connect(&router,&FlightDataRouter::liveRestored,this,[this](quint64 generation) {
        if (!mShutdown && mProduction && mWantStop && mExpectedGeneration != std::numeric_limits<quint64>::max()
            && generation == mExpectedGeneration+1 && live() && !mJob) {
            mOwnReplay = mWantStop = false; mState = State::Idle; mTimer.stop(); notifyStatus();
        }
    });
    if (mIsolated || mProduction) {
        const bool registered = router.registerResetParticipant("ReplayService",this,[this](FlightSourceToken token) {
            mScheduler.stop();
            if (mWantStop) retireReplayWork(); // Stop may precede a deferred Begin
            // Acknowledge only this owner's actual scheduling reset. Other reset
            // participants still own their barriers. Isolated exit stays withheld.
            const bool entry = !mShutdown && mWantPlay && !mWantStop
                && token.origin == FlightSourceOrigin::Replay && token.generation == mExpectedGeneration;
            const bool exit = mProduction && mWantStop && mOwnReplay
                && mExpectedGeneration != std::numeric_limits<quint64>::max()
                && token.origin == FlightSourceOrigin::Live && token.generation == mExpectedGeneration+1;
            if ((entry || exit) && mRouter) mRouter->acknowledgeReset("ReplayService",token);
        });
        if (!registered) mIsolated = mProduction = false;
    }
}
ReplayService::~ReplayService() {
    // QObject owners must be destroyed on their owner thread, as with QTimer.
    Q_ASSERT(QThread::currentThread() == thread());
    shutdown();
}
bool ReplayService::shutdown() {
    if (QThread::currentThread() != thread()) return false;
    if (mShutdown) return true;
    mShutdown = true;
    retireReplayWork();
    mWantStop = true; mWantPlay = false; mPendingPath.clear(); mPreparedPath.clear();
    mTimer.stop(); mScheduler.stop(); mSnapshot.reset();
    if (mJob) mJob->canceled.store(true);
    // The worker never waits on the owner event loop or touches service objects.
    // Join before deleting QThread; deleteLater is only the normal async path.
    if (mWorker) { mWorker->wait(); delete mWorker.data(); }
    mJob.reset();
    mState = State::Stopping; // terminal: shutdown does not invent LIVE restoration
    notifyStatus();
    return true;
}
void ReplayService::notifyStatus() {
    if (mStatusScheduled) return;
    mStatusScheduled = true;
    QTimer::singleShot(0,this,[this] {
        mStatusScheduled = false;
        emit statusChanged(); // subscribers may Stop or destroy this owner
    });
}
bool ReplayService::preparedForEntry(const QString &path) const {
    return !mShutdown && !mJob && mSnapshot && !path.isEmpty() && path == mPreparedPath
        && (mState == State::Ready || (mState == State::Entering && mWantPlay && !mWantStop))
        && live() && mRouter->transitionToken().generation == mPreparedGeneration;
}
bool ReplayService::entryIntentValid() const {
    return mWantPlay && !mWantStop && preparedForEntry(mPreparedPath);
}
bool ReplayService::stepRate(bool increase) {
    if (platformFixedRates()) return false;
    if (mShutdown || !ownerThread() || (mState != State::Playing && mState != State::Paused)) return false;
    static const int rates[] = {1,2,4,16};
    int i = 0;
    while (i < 3 && rates[i] != rate()) ++i;
    const int next = i + (increase ? 1 : -1);
    if (next < 0 || next > 3 || !mScheduler.setRate(rates[next])) return false;
    notifyStatus(); return true;
}
bool ReplayService::increaseRate() { return stepRate(true); }
bool ReplayService::decreaseRate() { return stepRate(false); }
bool ReplayService::ownerThread() const {
    return QThread::currentThread() == thread() && mRouter && mRouter->onOwnerThread();
}
bool ReplayService::live() const {
    if (!ownerThread() || mRouter->transitionPending()) return false;
    if (platformNoDataReady()) return true;
    return mRouter->liveSideEffectsAllowed();
}
void ReplayService::fail(Error error, const QString &detail) {
    // Error publication must never leave a live historical admission window.
    // Retirement is immediate; rollback uses the existing Stop/reset/fresh-LIVE
    // protocol, never an assignment to LIVE or an invented acknowledgement.
    retireReplayWork();
    mScheduler.stop(); mSnapshot.reset(); mPendingPath.clear(); mPreparedPath.clear();
    mWantPlay = false;
    if (mJob) mJob->canceled.store(true);
    mWantStop = false;
    if (mOwnReplay && ownerThread() && mCoordinator && mRouter->coordinates(mCoordinator)) {
        const auto token = mRouter->transitionToken();
        mWantStop = (token.origin == FlightSourceOrigin::Replay && token.generation == mExpectedGeneration)
            || (mRouter->transitionPending() && token.origin == FlightSourceOrigin::Live
                && token.generation != std::numeric_limits<quint64>::max() && token.generation+1 == mExpectedGeneration);
    }
    if (mWantStop) mTimer.start();
    mError = error; mDetail = detail.left(512); mState = State::Error; notifyStatus();
}
bool ReplayService::load(const QString &path) {
    if (mShutdown || !live() || path.isEmpty() || path.size()>4096 || path.contains(QChar(0)) || QFile::encodeName(path).size()>4096
        || (mState != State::Idle && mState != State::Loading && mState != State::Ready && mState != State::Error)) return false;
    mScheduler.stop(); mSnapshot.reset(); mPreparedPath.clear(); mWantPlay = mWantStop = false;
    mPendingPath = path; mError = Error::None; mDetail.clear(); mState = State::Loading;
    if (mJob) mJob->canceled.store(true); else startLoad();
    mTimer.start(); notifyStatus(); return true;
}
void ReplayService::startLoad() {
    if (mShutdown || mJob || mPendingPath.isEmpty()) return;
    mJob = std::make_shared<ReplayLoadJob>();
    mJob->path = mPendingPath; mPendingPath.clear();
    auto *worker = new ReplayLoadWorker(mJob,this);
    mWorker = worker;
    const auto job = mJob;
    connect(worker,&QThread::finished,worker,&QObject::deleteLater);
    connect(worker,&QObject::destroyed,[job] { job->retired.store(true); });
    worker->start();
}
bool ReplayService::play() {
    if (!preparedForEntry(mPreparedPath) || mState != State::Ready || !mCoordinator
        || !mRouter->coordinates(mCoordinator)) return false;
    if (!mIsolated && !mProduction) { mError = Error::Capability; mDetail = "Replay capability disabled"; notifyStatus(); return false; }
    const auto before = mRouter->transitionToken();
    if (before.generation == std::numeric_limits<quint64>::max()) return false;
    mError = Error::None; mDetail.clear();
    mExpectedGeneration = before.generation+1; mOwnReplay = true; mWantPlay = true; mState = State::Entering;
    const QPointer<ReplayService> alive(this);
    const bool accepted = mCoordinator->requestBeginReplay();
    if (!alive || mShutdown) return false;
    if (!accepted) {
        mWantPlay = false; mOwnReplay = false; mState = State::Ready; mError = Error::Transition; notifyStatus(); return false;
    }
    mTimer.start(); notifyStatus(); return true; // only intent accepted, NOT permission to publish
}
bool ReplayService::pause() {
    if (mShutdown || !ownerThread() || mState != State::Playing || !mScheduler.pause()) return false;
    mState = State::Paused; notifyStatus(); return true;
}
bool ReplayService::resume() {
    if (mShutdown || !ownerThread() || mState != State::Paused || !mScheduler.resume()) return false;
    mState = State::Playing; notifyStatus(); return true;
}
void ReplayService::stop() {
    if (mShutdown || !ownerThread()) return;
    if (mState == State::WaitingForLive) return;
    retireReplayWork(); // durable router fence, independent of End/coordinator
    mWantStop = true; mWantPlay = false; mPendingPath.clear(); mPreparedPath.clear();
    mScheduler.stop(); mSnapshot.reset();
    if (mJob) mJob->canceled.store(true);
    mState = State::Stopping; mTimer.start(); notifyStatus();
    // Fence queued historical work before publication unwinds. Waiting for the
    // next 20 ms tick would allow an already queued frame to commit after Stop.
    if (mOwnReplay && mCoordinator && mRouter->transitionToken().origin == FlightSourceOrigin::Replay
        && mRouter->transitionToken().generation == mExpectedGeneration) {
        const QPointer<ReplayService> alive(this);
        mCoordinator->requestEndReplay();
        if (!alive || mShutdown) return;
        if (mRouter && mRouter->transitionToken().origin == FlightSourceOrigin::Live
            && !mRouter->transitionPending()) {
            if (mRouter->resetFailed()) { fail(Error::Transition,"LIVE restoration participant failed"); return; }
            mState = live() ? State::Idle : State::WaitingForLive; mOwnReplay = false;
            if (mState == State::Idle) mWantStop = false;
        }
    }
}
void ReplayService::retireReplayWork() {
    if (!mOwnReplay || !ownerThread()) return;
    const auto token = mRouter->transitionToken();
    if (token.origin == FlightSourceOrigin::Replay && token.generation == mExpectedGeneration)
        mRouter->retireReplayGeneration(token);
}
void ReplayService::observeCommit() {
    if (!ownerThread() || !mScheduler.pending()) return;
    const auto stamp = mRouter->frameState().lastCommit;
    mScheduler.acknowledge(stamp.source,stamp.observationId);
}
void ReplayService::tick() {
    if (mShutdown || mTicking) return;
    const auto previousState = mState;
    mTicking = true;
    const QPointer<ReplayService> alive(this);
    const auto work = [this,alive] {
        if (!ownerThread() || !mCoordinator) {
            retireReplayWork();
            mScheduler.stop(); mSnapshot.reset(); mPendingPath.clear();
            if (mJob) {
                mJob->canceled.store(true);
                if (mJob->retired.load()) mJob.reset();
            }
            fail(Error::Transition,"Boundary retired"); return;
        }
        if (mJob && mJob->retired.load()) {
            const bool canceled = mJob->canceled.load();
            const QString loadedPath = mJob->path;
            auto loaded = std::move(mJob->result); mJob.reset();
            if (!mPendingPath.isEmpty()) { loaded.snapshot.reset(); startLoad(); return; }
            if (!mWantStop && !canceled) {
                if (!live()) { fail(Error::Transition,"LIVE ownership changed while loading"); return; }
                if (!loaded.ok()) { fail(loaded.error,loaded.detail); return; }
                mSnapshot = std::move(loaded.snapshot); mState = State::Ready;
                mPreparedPath = loadedPath; mPreparedGeneration = mRouter->transitionToken().generation;
            }
        }
        if (mWantStop) {
            if (mRouter->transitionToken().origin == FlightSourceOrigin::Live && mRouter->resetFailed()) {
                fail(Error::Transition,"LIVE restoration participant failed"); return;
            }
            if (mRouter->transitionPending()) return; // pending Begin must settle, then retire it
            if (mRouter->transitionToken().origin == FlightSourceOrigin::Replay) {
                if (!mOwnReplay || mRouter->transitionToken().generation != mExpectedGeneration) {
                    fail(Error::Transition,"Replay ownership changed before Stop"); return;
                }
                mCoordinator->requestEndReplay(); // may be refused while entry/publication unwinds
                if (!alive || mShutdown) return;
                if (!mRouter || mRouter->transitionToken().origin == FlightSourceOrigin::Replay) return;
                if (mRouter->resetFailed()) { fail(Error::Transition,"LIVE restoration participant failed"); return; }
                mState = live() ? State::Idle : State::WaitingForLive; mOwnReplay = false;
                if (mState == State::Idle) mWantStop = false;
            } else if (live() && !mJob) { mState = State::Idle; mOwnReplay = mWantStop = false; }
            else if (!mJob) mState = State::WaitingForLive;
            return;
        }
        if (mState == State::Entering) {
            if (mRouter->transitionPending() || mRouter->publicationActive()) return;
            const auto token = mRouter->transitionToken();
            if (token.origin != FlightSourceOrigin::Replay || token.generation != mExpectedGeneration) {
                fail(Error::Transition,"Entry did not establish the reserved generation"); return;
            }
            if (mRouter->resetFailed()) { fail(Error::Transition,"Source reset participant failed"); return; }
            if (!mRouter->publicationOpen()) return;
            if (!mScheduler.prepare(mSnapshot,token) || !mScheduler.play()) { fail(Error::Publication,"Scheduler rejected recording"); return; }
            if (!applyPlatformRate()) {
                fail(Error::Publication,"Desktop playback rate rejected"); return;
            }
            mWantPlay = false; mState = State::Playing;
        }
        if (mState == State::Playing || mState == State::Paused || mState == State::Ended) {
            const auto token = mRouter->transitionToken();
            if (token.origin != FlightSourceOrigin::Replay || token.generation != mExpectedGeneration || !mRouter->publicationOpen()) {
                mScheduler.stop(); mSnapshot.reset(); fail(Error::Transition,"Replay generation or barrier retired"); return;
            }
            observeCommit();
            if (mState == State::Playing) {
                mScheduler.pump([this,alive](const FlightDataFrame &frame) {
                    if (!mRouter || mWantStop) return false;
                    const bool accepted = mRouter->submitFrame(frame);
                    if (alive && mRouter) observeCommit();
                    return accepted;
                });
                if (!alive) return;
            }
            if (mWantStop) return;
            if (mScheduler.error() != PlaybackScheduler::Error::None) { fail(Error::Publication,"Frame conversion/publication failed"); return; }
            if (mScheduler.ended()) mState = State::Ended;
        }
    };
    work();
    if (!alive) return;
    mTicking = false;
    if (mState != previousState) notifyStatus();
    if (!mJob && (mState == State::Idle || mState == State::Ready
            || (mState == State::Error && !mWantStop) || mState == State::WaitingForLive)) mTimer.stop();
}
