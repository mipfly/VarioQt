#ifndef DEMOSERVICE_H
#define DEMOSERVICE_H
#include "DemoPresentation.h"
#include <QTimer>
#include <memory>

// Application-thread lifecycle. Compiled/wired in production, but activation is
// disabled by default; only the menu controller supplies a scoped entry permit.
// Audio is admitted only through the generation-checked presentation binding.
class DemoService : public QObject {
public:
    enum class Activation { Disabled, ExplicitlyEnabled };
    enum class State { Idle, Preparing, Prepared, Playing, Seeking, Stopped, Error, Shutdown };
    DemoService(FlightDataRouter &router, SourceTransitionCoordinator &coordinator,
                QObject *parent = nullptr, Activation activation = Activation::Disabled,
                RawDemoPlayer::Now clock = RawDemoPlayer::Now());
    ~DemoService();
    static DemoService &instance();
    bool prepare(const QString &path, const QByteArray &sha256,
                 const RawDemoPlayer::Limits &limits = RawDemoPlayer::Limits());
    bool activate();
    bool beginSeek(RawDemoPlayer::Direction direction);
    bool updateSeek(); // held seek advances on the worker's monotonic clock
    bool endSeek();
    void stop();
    void shutdown(); // cancellation + fencing, NEVER join/wait on the GUI thread
    State state() const { return mState; }
    qint64 currentSourcePosition() const { return mPosition; }
    qint64 sourceDuration() const { return mDuration; }
    bool audioEligible() const;
    DemoAudioState audioState() const { return mPresentation.audioState(); }
    bool bindAudio(QObject *owner, std::function<void(const DemoAudioState &)> publish,
                   std::function<void()> invalidate) {
        return mPresentation.bindAudio(owner,std::move(publish),std::move(invalidate));
    }
    DemoFlightHistory &history() { return mPresentation.history(); }
    bool workerRunning() const;
    void poll(); // bounded application-thread delivery; also deterministic test seam
private:
    friend class DemoUiController;
    bool prepareFromMenu(const QString &path);
    bool activateFromMenu(FlightDataSession::Guard guard);
    bool mMenuPreparing = false, mMenuActivating = false;
    struct Control;
    class Worker;
    bool onOwnerThread() const;
    bool transport(int command);
    void fail();
    QPointer<FlightDataRouter> mRouter;
    DemoPresentation mPresentation;
    std::shared_ptr<Control> mControl;
    QTimer mPoll;
    Activation mActivation;
    RawDemoPlayer::Now mClock;
    State mState = State::Idle;
    quint64 mCommand = 0;
    qint64 mPosition = 0, mDuration = 0;
    bool mHeld = false, mReleasing = false, mPolling = false;
    int mDirection = 0;
};
#endif
