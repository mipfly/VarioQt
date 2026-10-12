#include "FlightDataSession.h"

// Implemented separately: the runtime policy can be tested without managers,
// sockets, settings, a network stack, sound hardware or logger commands.
bool canEnterProductionReplay();

FlightDataSession::FlightDataSession(EntryCheck entryCheck) : mEntryCheck(entryCheck) {}

FlightDataSession::~FlightDataSession() { mLifetime.reset(); }

FlightDataSession &FlightDataSession::instance()
{
    // Process-lifetime policy: sinks may query it during singleton destruction.
    // It deliberately performs no shutdown work or implicit transition to LIVE.
    static FlightDataSession *session = new FlightDataSession(canEnterProductionReplay);
    return *session;
}

bool FlightDataSession::enterReplay()
{
    if (mBoundaryRetired.load()) return false;
    if ((mTransitionGuard && !mTransitionGuard()) || mTransitioning) return false;
    if (isReplay()) return true;
    if (state() != State::Live || recordingRequested() || !mEntryCheck || !mEntryCheck())
        return false;
    // Publish inhibition before the caller can accept any future replay data.
    mTransitioning = true;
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
    if ((mTransitionGuard && !mTransitionGuard()) || mTransitioning || !isReplay()) return;
    mTransitioning = true;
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
