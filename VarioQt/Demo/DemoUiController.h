#ifndef DEMOUICONTROLLER_H
#define DEMOUICONTROLLER_H
#include "DemoService.h"
#include "Hardware/ButtonInputTrace.h"

// Presentation/physical-control adapter, not a second playback clock. Only this
// explicit menu-request path can obtain the service's scoped production permit.
class DemoUiController : public QObject {
public:
    enum class State { Idle, Preparing, Play, SeekArmed, FF, Rew, Stopping, Error };
    enum class Event { Down, Short, Long, Released };
    struct Hooks {
        std::function<bool()> canEnter, shutdownRequested;
        std::function<void(int)> navigate;
        std::function<void(const QString &)> changed;
        std::function<void(const QString &)> returned; // empty = ordinary exit
    };
    DemoUiController(DemoService &service, Hooks hooks, QObject *parent = nullptr);
    ~DemoUiController();
#ifdef VARIOQT_INPUT_TRACE
    ButtonInputTrace::Context inputTraceContext() const {
        auto c=ButtonInputTrace::context(mService.audioState());
        c.state=static_cast<int>(mState); c.armed=mArmed; c.held=mHeld; return c;
    }
#endif
    bool launch(const QString &path, int upButton);
    bool button(int button, Event event);
    void refresh();
    void exit();
    State state() const { return mState; }
    bool active() const { return mIntent; }
    unsigned heldButtons() const { return mDownMask; }
    QString indicator() const;
    static QString formatTime(qint64 milliseconds);
private:
    bool eligible() const;
    void finish(const QString &error);
    DemoService &mService;
    Hooks mHooks;
    QTimer mRefresh;
    State mState = State::Idle;
    bool mIntent = false, mArmed = false;
    int mHeld = 0, mUp = 2;
    unsigned mDownMask = 0, mConsumedShort = 0;
    QString mLastText;
};
#endif
