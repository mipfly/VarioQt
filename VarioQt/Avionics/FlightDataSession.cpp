#include "Application/PlaybackPolicy.h"
#include "Application/SimulationPolicy.h"
#include "FlightDataSession.h"

// Implemented separately: the runtime policy can be tested without managers,
// sockets, settings, a network stack, sound hardware or logger commands.
bool canEnterProductionReplay();

FlightDataSession::FlightDataSession(EntryCheck entryCheck, EntryCheck demoEntryCheck)
    : mEntryCheck(entryCheck), mDemoEntryCheck(demoEntryCheck) {}

FlightDataSession::~FlightDataSession() { mLifetime.reset(); }

FlightDataSession &FlightDataSession::instance()
{
    // Process-lifetime policy: sinks may query it during singleton destruction.
    // It deliberately performs no shutdown work or implicit transition to LIVE.
    static FlightDataSession *session = new FlightDataSession(
        PlaybackPolicy::sessionEntryCheck()
    );
    return *session;
}

bool FlightDataSession::enterReplay()
{
    if (!SimulationPolicy::sessionEntryAllowed() || mBoundaryRetired.load()) return false;
    if ((mTransitionGuard && !mTransitionGuard()) || mTransitioning) return false;
    if (isReplay()) return true;
    const bool noData = PlaybackPolicy::noDataReplayEntry(mBoundaryOwner);
    if ((state() != State::Live && !noData) || mGeneration == ~quint64(0) || mReplayIsolationRevision.load() == ~quint64(0)
            || recordingRequested() || !mEntryCheck || !mEntryCheck())
        return false;
    // Publish inhibition before the caller can accept any future replay data.
    mTransitioning = true;
    ++mReplayIsolationRevision; // revoke before exposing historical ownership
    if (noData) mReplayRestorationPending.store(false);
    mState.store(State::Replay);
    ++mGeneration;
    const auto resetHook = mSourceResetHook;
    const std::weak_ptr<char> lifetime = mLifetime;
    if (resetHook) resetHook(mGeneration);
    if (lifetime.expired()) return false;
    mTransitioning = false;
    return true;
}

void FlightDataSession::leaveReplay()
{
    if (mBoundaryRetired.load()) return;
    if ((mTransitionGuard && !mTransitionGuard()) || mTransitioning || !isReplay()
            || mGeneration == ~quint64(0) || mReplayIsolationRevision.load() == ~quint64(0)) return;
    mTransitioning = true;
    mReplayRestorationPending.store(true);
    ++mReplayIsolationRevision; // old LIVE commands cannot resurrect on restore
    mState.store(State::LiveWaitingForFreshData);
    ++mGeneration;
    const auto resetHook = mSourceResetHook;
    const std::weak_ptr<char> lifetime = mLifetime;
    if (resetHook) resetHook(mGeneration);
    if (lifetime.expired()) return;
    mTransitioning = false;
}

bool FlightDataSession::confirmFreshLiveData(quint64 expectedGeneration)
{
    if (mBoundaryRetired.load()) return false;
    if ((mFreshGuard && !mFreshGuard()) || mTransitioning || state() != State::LiveWaitingForFreshData || generation() != expectedGeneration)
        return false;
    mState.store(State::Live);
    mReplayRestorationPending.store(false);
    return true;
}

void FlightDataSession::noteRecordingRequested()
{
    if (allowsFlightSideEffects()) mRecordingRequested.store(true);
}

void FlightDataSession::noteStopRecordingRequested()
{
    if (allowsFlightSideEffects()) mRecordingRequested.store(false);
}

// DEMO has an independent entry policy. The process singleton intentionally
// supplies no policy: production activation remains disabled through D2-B.
bool FlightDataSession::enterDemo()
{
    if (!SimulationPolicy::sessionEntryAllowed() || state() != State::Live || recordingRequested() || ((!mDemoEntryCheck || !mDemoEntryCheck())
            && (!mDemoMenuGuard || !mDemoMenuGuard()))) return false;
    return demoBoundary(State::Demo);
}
bool FlightDataSession::resetDemo()
{
    return isDemo() && demoBoundary(State::Demo);
}
bool FlightDataSession::leaveDemo()
{
    return isDemo() && demoBoundary(State::LiveWaitingForFreshData);
}
bool FlightDataSession::demoBoundary(State next)
{
    if (mBoundaryRetired.load() || !mBoundaryOwner || !mTransitionGuard
            || !mTransitionGuard() || mTransitioning || mGeneration == ~quint64(0)) return false;
    mTransitioning = true;
    mState.store(next); // inhibit effects before any reset callback
    ++mGeneration;
    const auto hook = mSourceResetHook;
    const std::weak_ptr<char> lifetime = mLifetime;
    if (hook) hook(mGeneration);
    if (lifetime.expired()) return false;
    mTransitioning = false;
    return true;
}
