#include "Hardware/ButtonInputTrace.h"
#include "DemoService.h"
#include <QCoreApplication>
#include <QThread>
#include <QScopeGuard>
#include <atomic>
#include <mutex>

struct DemoService::Control {
    quint64 activation = 0;
    std::atomic<bool> canceled{false}, running{true}, active{false};
    std::mutex mutex;
    // Single-slot mailbox: the worker cannot advance until its batch is drained.
    // Commands replace pending commands/batches; never an unbounded Qt event queue.
    quint64 command = 0, deliveredCommand = 0;
    int operation = 0; // 1 forward, 2 backward, 3 release
    int direction = 1;
    bool full = false;
    RawDemoPlayer::Turn batch;
    RawDemoPlayer::Context context;
    RawDemoPlayer::State state = RawDemoPlayer::State::Idle;
    qint64 position = 0, duration = 0;
};
class DemoService::Worker : public QThread {
public:
    Worker(std::shared_ptr<Control> control, QString path, QByteArray sha,
           RawDemoPlayer::Limits limits, RawDemoPlayer::Now clock)
        : c(std::move(control)), path(std::move(path)), sha(std::move(sha)), limits(limits), clock(clock) {}
    void run() override {
        QElapsedTimer monotonic; monotonic.start();
        bool started = false;
        qint64 anchor = 0;
        // Validation/prepared time is not playback time. A delayed activation
        // still starts at source zero, without a catch-up burst or Late error.
        RawDemoPlayer player([&] {
            const qint64 now = clock ? clock() : monotonic.elapsed();
            if (now < 0 || (started && now < anchor)) return qint64(-1);
            if (!c->active.load()) return qint64(0);
            if (!started) { anchor = now; started = true; }
            return now-anchor;
        });
        bool ok = player.begin(path,limits,sha), prepared = false;
        quint64 command = 0;
        while (!c->canceled.load()) {
            bool full;
            int operation = 0, direction = 1;
            {
                std::lock_guard<std::mutex> lock(c->mutex);
                full = c->full;
                if (command != c->command) {
                    command = c->command; operation = c->operation;
                    direction = c->direction;
                    c->full = full = false;
                }
            }
            if (operation) {
                if (operation == 3) {
                    // Press/release can coalesce before the worker's next turn.
                    if (player.state() == RawDemoPlayer::State::Playing)
                        ok = player.beginSeek(direction == 1 ? RawDemoPlayer::Direction::Forward : RawDemoPlayer::Direction::Backward);
                    if (ok) ok = player.endSeek();
                }
                else ok = player.beginSeek(operation == 1 ? RawDemoPlayer::Direction::Forward : RawDemoPlayer::Direction::Backward);
            }
            if (full) { msleep(1); continue; }
            RawDemoPlayer::Turn batch;
            if (ok && (!prepared || c->active.load())) batch = player.turn();
            const auto state = player.state();
            const bool error = !ok || state == RawDemoPlayer::State::Failed || state == RawDemoPlayer::State::Stopped;
            if (error || state == RawDemoPlayer::State::Playing || state == RawDemoPlayer::State::Seeking) {
                std::lock_guard<std::mutex> lock(c->mutex);
                if (command == c->command) {
                    c->batch = batch; c->context = player.context();
                    c->context.activation = c->activation;
                    for (auto &observation : c->batch.observations) observation.activation = c->activation;
                    c->state = error ? RawDemoPlayer::State::Failed : state;
                    c->position = player.currentSourcePosition(); c->duration = player.sourceDuration();
                    c->deliveredCommand = command; c->full = true;
                }
                prepared = true;
            }
            if (error) break;
            msleep(1); // cooperative yield; no GUI I/O or catch-up loop
        }
        player.stop();
        c->running.store(false);
    }
private:
    std::shared_ptr<Control> c;
    QString path;
    QByteArray sha;
    RawDemoPlayer::Limits limits;
    RawDemoPlayer::Now clock;
};
DemoService::DemoService(FlightDataRouter &router, SourceTransitionCoordinator &coordinator,
        QObject *parent, Activation activation, RawDemoPlayer::Now clock)
    : QObject(parent), mRouter(&router), mPresentation(router,coordinator), mActivation(activation), mClock(clock) {
    mPoll.setInterval(1);
    connect(&mPoll,&QTimer::timeout,this,[this] { poll(); });
    connect(&router,&QObject::destroyed,this,[this] { shutdown(); });
    if (QCoreApplication::instance())
        connect(QCoreApplication::instance(),&QCoreApplication::aboutToQuit,this,[this] { shutdown(); },Qt::DirectConnection);
}
DemoService::~DemoService() { shutdown(); }
DemoService &DemoService::instance() {
    static auto *service = new DemoService(FlightDataRouter::instance(),SourceTransitionCoordinator::instance());
    return *service;
}
bool DemoService::onOwnerThread() const {
    return QThread::currentThread() == thread() && mRouter && mRouter->onOwnerThread();
}
bool DemoService::prepare(const QString &path, const QByteArray &sha, const RawDemoPlayer::Limits &limits) {
    if (!onOwnerThread() || mState == State::Shutdown || workerRunning()
            || (mState != State::Idle && mState != State::Stopped && mState != State::Error)
            || !mRouter->liveSideEffectsAllowed() || mRouter->transitionPending()
            || limits.eventsPerTurn < 1 || limits.eventsPerTurn > 32 || (sha.size() != 64 && !(mMenuPreparing && sha.isEmpty()))) return false;
    static std::atomic<quint64> activation{0};
    const quint64 identity = ++activation;
    if (!identity) return false; // never publish a wrapped activation identity
    mControl = std::make_shared<Control>(); mControl->activation = identity; mCommand = 0;
    mPosition = mDuration = 0; mHeld = mReleasing = false;
    mState = State::Preparing;
    auto *worker = new Worker(mControl,path,sha,limits,mClock);
    connect(worker,&QThread::finished,worker,&QObject::deleteLater);
    worker->start(); mPoll.start();
    return true;
}
bool DemoService::activate() {
    const QPointer<DemoService> alive(this);
    if (!onOwnerThread() || (mActivation != Activation::ExplicitlyEnabled && !mMenuActivating) || mState != State::Prepared
            || !mPresentation.activate() || !alive) return false;
    if (mState != State::Prepared || mControl->canceled.load()) { stop(); return false; }
    mState = State::Playing; mControl->active.store(true); return true;
}
bool DemoService::transport(int command) {
    if (!onOwnerThread() || !mControl || !workerRunning()
            || (mState != State::Playing && mState != State::Seeking) || mReleasing) return false;
    if (command == 3 && !mHeld) return false;
    if (command != 3 && mHeld && mDirection == command) return false;
    mPresentation.suspend(); // close publication/audio BEFORE worker command delivery
    mHeld = command != 3; mReleasing = command == 3; mState = State::Seeking;
    if (command != 3) mDirection = command;
    std::lock_guard<std::mutex> lock(mControl->mutex);
    ++mCommand; mControl->command = mCommand; mControl->operation = command;
    mControl->direction = mDirection;
    mControl->full = false; mControl->batch = RawDemoPlayer::Turn();
    return true;
}
bool DemoService::beginSeek(RawDemoPlayer::Direction direction) {
#ifdef VARIOQT_INPUT_TRACE
    const QPointer<DemoService> traceOwner(this);
    auto inputTrace=ButtonInputTrace::scope("service","beginSeek",0,static_cast<int>(direction),[traceOwner] {
        ButtonInputTrace::Context c;
        if (traceOwner) { c=ButtonInputTrace::context(traceOwner->audioState()); c.state=static_cast<int>(traceOwner->state()); }
        else c.state=-2;
        return c;
    });
#endif

    if (direction != RawDemoPlayer::Direction::Forward && direction != RawDemoPlayer::Direction::Backward) ONEX_INPUT_RETURN(false);
    const bool accepted=transport(direction == RawDemoPlayer::Direction::Forward ? 1 : 2);
    ONEX_INPUT_RETURN(accepted);
}
bool DemoService::endSeek() {
#ifdef VARIOQT_INPUT_TRACE
    const QPointer<DemoService> traceOwner(this);
    auto inputTrace=ButtonInputTrace::scope("service","endSeek",0,0,[traceOwner] {
        ButtonInputTrace::Context c;
        if (traceOwner) { c=ButtonInputTrace::context(traceOwner->audioState()); c.state=static_cast<int>(traceOwner->state()); }
        else c.state=-2;
        return c;
    });
#endif
 const bool accepted=transport(3); ONEX_INPUT_RETURN(accepted); }
bool DemoService::updateSeek() { return onOwnerThread() && mState == State::Seeking && mHeld; }
void DemoService::poll() {
    if (!onOwnerThread() || mPolling || !mControl || mState == State::Stopped || mState == State::Error || mState == State::Shutdown) return;
    mPolling = true;
    const QPointer<DemoService> alive(this);
    const auto guard = qScopeGuard([alive] { if (alive) alive->mPolling = false; });
    // Do not hold a mailbox mutex across model signals/reset participants.
    RawDemoPlayer::Turn batch;
    RawDemoPlayer::Context context;
    RawDemoPlayer::State state;
    {
        std::lock_guard<std::mutex> lock(mControl->mutex);
        if (!mControl->full || mControl->deliveredCommand != mCommand) return;
        batch = mControl->batch; context = mControl->context; state = mControl->state;
        mPosition = mControl->position; mDuration = mControl->duration;
    }
    if (state == RawDemoPlayer::State::Failed) { fail(); return; }
    if (mState == State::Preparing) mState = State::Prepared;
    if (mState == State::Prepared) return; // retain initial batch until explicit activation
    if (mRouter->publicationActive() || mRouter->transitionPending()) return;
    const bool synchronized = mPresentation.synchronize(context);
    if (!alive) return;
    if (!synchronized) { fail(); return; }
    if (!mPresentation.ready()) return; // reset ACKs: hold this one batch, backpressure worker
    const auto control = mControl;
    const quint64 command = mCommand;
    for (const auto &observation : batch.observations) {
        const bool consumed = mPresentation.consume(observation);
        if (!alive) return;
        if (!consumed) { fail(); return; }
        // Direct presentation receivers may stop/seek/shutdown the service.
        if (mControl != control || command != mCommand || !control->active.load()
                || mState == State::Shutdown || mState == State::Error || mState == State::Stopped) return;
    }
    if (context.mode == RawDemoPlayer::Mode::Play) { mState = State::Playing; mReleasing = false; }
    else mState = State::Seeking;
    std::lock_guard<std::mutex> lock(control->mutex);
    if (command == control->command) { control->full = false; control->batch = RawDemoPlayer::Turn(); }
}
void DemoService::stop() {
    if (QThread::currentThread() != thread()) return;
    const QPointer<DemoService> alive(this);
    mPoll.stop(); mHeld = mReleasing = false; ++mCommand;
    if (mControl) { mControl->active.store(false); mControl->canceled.store(true); }
    const bool ok = mPresentation.stop();
    if (!alive) return;
    if (mState != State::Shutdown) mState = ok ? State::Stopped : State::Error;
}
void DemoService::fail() {
    const QPointer<DemoService> alive(this);
    stop(); if (alive && mState != State::Shutdown) mState = State::Error;
}
void DemoService::shutdown() {
    if (QThread::currentThread() != thread()) return;
    mState = State::Shutdown; stop();
}
bool DemoService::audioEligible() const {
    return onOwnerThread() && mState == State::Playing && mPresentation.audioEligible();
}
bool DemoService::workerRunning() const { return mControl && mControl->running.load(); }

bool DemoService::prepareFromMenu(const QString &path) {
    if (!onOwnerThread() || mMenuPreparing) return false;
    mMenuPreparing = true;
    const bool ok = prepare(path,QByteArray()); // full worker validation/hash; no GUI file reads
    mMenuPreparing = false;
    return ok;
}
bool DemoService::activateFromMenu(FlightDataSession::Guard guard) {
    if (!onOwnerThread() || !guard || !guard() || mMenuActivating || mRouter->mSession.mDemoMenuGuard) return false;
    const QPointer<DemoService> alive(this);
    const QPointer<FlightDataRouter> router(mRouter);
    mMenuActivating = true;
    mRouter->mSession.mDemoMenuGuard = std::move(guard);
    const auto clear = qScopeGuard([alive,router] {
        if (router && router->onOwnerThread()) router->mSession.mDemoMenuGuard = {};
        if (alive) alive->mMenuActivating = false;
    });
    return activate();
}
