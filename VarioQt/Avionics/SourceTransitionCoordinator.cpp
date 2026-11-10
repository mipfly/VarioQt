#include "SourceTransitionCoordinator.h"
#include <QTimer>
#include <QThread>

SourceTransitionCoordinator::SourceTransitionCoordinator(FlightDataRouter &router, QObject *parent)
    : QObject(parent), mRouter(&router) {
    if (!router.onOwnerThread() || router.mCoordinator) return;
    router.mCoordinator = this; mOwnsBoundary = true;
    connect(&router, &FlightDataRouter::publicationUnwound, this, [this] { schedule(); });
    connect(&router, &FlightDataRouter::resetAcknowledged, this, [this] { schedule(); });
}
SourceTransitionCoordinator::~SourceTransitionCoordinator() {
    if (mOwnsBoundary && mRouter) {
        // Dropping a pending End must never reopen queued historical work.
        // In LIVE this is a no-op; no source transition or freshness is invented.
        mRouter->retireReplayGeneration(mRouter->transitionToken());
        mRouter->retireDemoGeneration(mRouter->transitionToken());
        mRouter->mTransitionAuthorized = false;
        mRouter->mCoordinator = nullptr;
        mRouter->mTransitionQueued = false;
        emit mRouter->transitionRequestResolved();
    }
}
SourceTransitionCoordinator &SourceTransitionCoordinator::instance() {
    static auto *coordinator = new SourceTransitionCoordinator(FlightDataRouter::instance());
    return *coordinator;
}
bool SourceTransitionCoordinator::requestBeginReplay() { return request(Request::Begin); }
bool SourceTransitionCoordinator::requestEndReplay() { return request(Request::End); }
bool SourceTransitionCoordinator::requestBeginDemo() { return request(Request::BeginDemo); }
bool SourceTransitionCoordinator::requestResetDemo() { return request(Request::ResetDemo); }
bool SourceTransitionCoordinator::requestEndDemo() { return request(Request::EndDemo); }
bool SourceTransitionCoordinator::request(Request next) {
    if (QThread::currentThread() != thread()) return false;
    if (!mOwnsBoundary || !mRouter || !mRouter->onOwnerThread() || mBusy) return false;
    if (mRouter->publicationActive()) {
        if (mPending != Request::None && mPending != next) return false;
        mPending = next; // identical pending requests coalesce
        const bool changed = !mRouter->mTransitionQueued;
        mRouter->mTransitionQueued = true;
        if (changed) emit mRouter->publicationEligibilityChanged();
        return true;
    }
    if (mPending != Request::None) return false;
    return execute(next);
}
bool SourceTransitionCoordinator::execute(Request next) {
    // Queued work may outlive the plain session while its router survives.
    // Check the router's lifetime gate before touching the session reference.
    if (!mOwnsBoundary || !mRouter) return false;
    if (!mRouter->onOwnerThread()) {
        mRouter->mTransitionQueued = false;
        emit mRouter->transitionRequestResolved();
        return false;
    }
    const QPointer<SourceTransitionCoordinator> alive(this);
    mBusy = true;
    mRouter->mTransitionQueued = false;
    mRouter->mTransitionAuthorized = true;
    auto &session = mRouter->mSession;
    const quint64 before = session.generation();
    bool ok = false;
    if (next == Request::Begin) ok = session.enterReplay();
    else if (next == Request::End) session.leaveReplay();
    else if (next == Request::BeginDemo) ok = session.enterDemo();
    else if (next == Request::ResetDemo) ok = session.resetDemo();
    else if (next == Request::EndDemo) ok = session.leaveDemo();
    // A reset participant can destroy the router while the session call runs.
    if (!alive) return false;
    mBusy = false;
    if (!mRouter) return false;
    mRouter->mTransitionAuthorized = false;
    if (!mRouter->onOwnerThread()) return false; // session may have been retired in reset fan-out
    if (next == Request::End) ok = session.generation() != before;
    if (session.generation() != before)
        mRouter->markResetComplete(mRouter->transitionToken());
    // The eligibility notification can retire either owner during completion.
    if (!alive || !mRouter) return false;
    emit mRouter->transitionRequestResolved();
    return ok;
}
void SourceTransitionCoordinator::schedule() {
    if (!mOwnsBoundary || !mRouter || mScheduled || (mPending == Request::None
            && (!mRouter->mTransitionActive || mRouter->mResetComplete))) return;
    mScheduled = true;
    QTimer::singleShot(0, this, [this] {
        mScheduled = false;
        if (!mRouter) return;
        if (mBusy || mRouter->publicationActive()) return; // unwind will reschedule
        const Request next = mPending; mPending = Request::None;
        if (next != Request::None) execute(next);
        else mRouter->markResetComplete(mRouter->transitionToken());
    });
}
