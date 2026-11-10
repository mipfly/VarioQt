#include "Hardware/ButtonInputTrace.h"
#include "DemoUiController.h"
#include <QDir>

DemoUiController::DemoUiController(DemoService &service, Hooks hooks, QObject *parent)
    : QObject(parent), mService(service), mHooks(std::move(hooks)) {
    mRefresh.setInterval(100); // source counters, at most ten invalidations/second
    connect(&mRefresh,&QTimer::timeout,this,[this] { refresh(); });
}
DemoUiController::~DemoUiController() {
    mRefresh.stop();
    if (mIntent) mService.stop();
}
bool DemoUiController::eligible() const {
    return mIntent && mHooks.canEnter && mHooks.canEnter()
        && (!mHooks.shutdownRequested || !mHooks.shutdownRequested());
}
bool DemoUiController::launch(const QString &path, int upButton) {
    if (mIntent || mService.workerRunning() || (upButton != 2 && upButton != 3)
            || !QDir::isAbsolutePath(path)) return false;
    mIntent = true; mArmed = false; mHeld = 0; mUp = upButton;
    mState = State::Preparing; mLastText.clear();
    if (!eligible() || !mService.prepareFromMenu(path)) {
        // Never stop another source/service when an entry check rejects us.
        mIntent = false; mState = State::Error; return false;
    }
    mRefresh.start(); refresh(); return true;
}
QString DemoUiController::formatTime(qint64 ms) {
    const qint64 seconds = qMax(qint64(0),ms)/1000;
    return QStringLiteral("%1:%2:%3").arg(seconds/3600,2,10,QChar('0'))
        .arg(seconds/60%60,2,10,QChar('0')).arg(seconds%60,2,10,QChar('0'));
}
QString DemoUiController::indicator() const {
    if (!mIntent) return QString();
    QString mode;
    switch (mState) {
    case State::Preparing: return QStringLiteral("DEMO  PREPARING");
    case State::SeekArmed: mode = QStringLiteral("SEEK ARMED"); break;
    case State::FF: mode = QStringLiteral("FF"); break;
    case State::Rew: mode = QStringLiteral("REW"); break;
    default: mode = QStringLiteral("PLAY"); break;
    }
    return QStringLiteral("DEMO  %1  %2 / %3").arg(mode,
        formatTime(mService.currentSourcePosition()),formatTime(mService.sourceDuration()));
}
void DemoUiController::refresh() {
    if (!mIntent) {
        if (!mService.workerRunning()) {
            mRefresh.stop(); if (mState == State::Stopping) mState = State::Idle;
        }
        return;
    }
    const QPointer<DemoUiController> alive(this);
    if (mService.state() == DemoService::State::Shutdown
            || (mHooks.shutdownRequested && mHooks.shutdownRequested())) { exit(); return; }
    const auto service = mService.state();
    if (service == DemoService::State::Error || service == DemoService::State::Stopped) {
        finish(QStringLiteral("DEMO stopped: recording or source validation failed")); return;
    }
    if (mState == State::Preparing && service == DemoService::State::Prepared) {
        // Recheck flight/recording/shutdown at the actual takeover, not just click time.
        const bool ok = eligible() && mService.activateFromMenu([alive] { return alive && alive->eligible(); });
        if (!alive || !mIntent) return;
        if (!ok) { finish(QStringLiteral("DEMO entry rejected: flight, recording or source state changed")); return; }
    }
    if (mService.state() == DemoService::State::Playing) {
        mState = mArmed ? State::SeekArmed : State::Play;
    } else if (mService.state() == DemoService::State::Seeking && mHeld) {
        mState = mHeld == mUp ? State::FF : State::Rew;
    }
    const auto text = indicator();
    if (text != mLastText) {
        mLastText = text;
        const auto changed = mHooks.changed;
        if (changed) changed(text); // may destroy this controller
    }
}
bool DemoUiController::button(int button, Event event) {
#ifdef VARIOQT_INPUT_TRACE
    const QPointer<DemoUiController> traceOwner(this);
    auto inputTrace=ButtonInputTrace::scope("controller",event==Event::Down?"Down":
        event==Event::Short?"Short":event==Event::Long?"Long":"Released",button,0,[traceOwner] {
            if (traceOwner) return traceOwner->inputTraceContext();
            ButtonInputTrace::Context c; c.state=-2; return c;
        });
#endif
    if (button < 1 || button > 3) ONEX_INPUT_RETURN(false); // POWER always follows the existing path
    const unsigned bit = 1u << button;
    if (event == Event::Released) {
        mDownMask &= ~bit; mConsumedShort &= ~bit;
        if (!mIntent) ONEX_INPUT_RETURN(false);
        if (button == mHeld) {
            mHeld = 0; mArmed = false;
            if (!mService.endSeek()) { finish(QStringLiteral("DEMO seek release failed")); ONEX_INPUT_RETURN(true); }
            refresh();
        }
        ONEX_INPUT_RETURN(true);
    }
    if (!mIntent) ONEX_INPUT_RETURN(false);
    if (event == Event::Down) mDownMask |= bit;
    if (event == Event::Long && button == 1) { exit(); ONEX_INPUT_RETURN(true); }
    if (mState == State::Preparing || mState == State::Stopping) ONEX_INPUT_RETURN(true);
    if (button == 1 && event == Event::Short) {
        if (!mHeld && mService.state() == DemoService::State::Playing) mArmed = !mArmed;
        refresh(); ONEX_INPUT_RETURN(true);
    }
    if (button == 2 || button == 3) {
        if (event == Event::Down && mArmed && button != mHeld) {
            const bool ok = mService.beginSeek(button == mUp ? RawDemoPlayer::Direction::Forward : RawDemoPlayer::Direction::Backward);
            if (!ok) { finish(QStringLiteral("DEMO seek entry failed")); ONEX_INPUT_RETURN(true); }
            mHeld = button; mConsumedShort |= bit; refresh();
        } else if (event == Event::Short && !mArmed && !mHeld && !(mConsumedShort & bit)) {
            const auto navigate = mHooks.navigate;
            if (navigate) navigate(button);
        }
        ONEX_INPUT_RETURN(true);
    }
    ONEX_INPUT_RETURN(true);
}
void DemoUiController::finish(const QString &error) {
    if (!mIntent) return;
    mIntent = false; mArmed = false; mHeld = 0;
    mState = error.isEmpty() ? State::Stopping : State::Error;
    const QPointer<DemoUiController> alive(this);
    mService.stop(); // publication fence precedes menu restoration
    if (!alive) return;
    mLastText.clear();
    const auto changed = mHooks.changed;
    if (changed) changed(QString());
    if (!alive) return;
    const auto returned = mHooks.returned;
    if (returned) returned(error);
}
void DemoUiController::exit() { finish(QString()); }
