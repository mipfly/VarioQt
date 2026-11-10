#include "Application/PlaybackPolicy.h"
#if !defined(VARIOQT_DESKTOP) || defined(__arm__) || defined(__aarch64__)
#error Desktop playback policy requires the native Desktop target
#endif
#include "Avionics/FlightDataRouter.h"
#ifdef VARIOQT_DESKTOP_IGC
#include "Desktop/DesktopIgc.h"
#endif

extern bool canEnterProductionReplay();

PlaybackPolicy::EntryCheck PlaybackPolicy::sessionEntryCheck()
{
#ifdef VARIOQT_DESKTOP_IGC
    return DesktopIgc::requested() ? DesktopIgc::entryAllowed : canEnterProductionReplay;
#else
    return canEnterProductionReplay;
#endif
}

bool PlaybackPolicy::noDataReplayEntry(const FlightDataRouter *router)
{
#ifdef VARIOQT_DESKTOP_IGC
    return router && router->desktopNoDataReady();
#else
    Q_UNUSED(router);
    return false;
#endif
}

bool PlaybackPolicy::clockRateAllowed(int rate)
{
    const bool allowed = rate == 1 || rate == 2 || rate == 4 || rate == 16
#ifdef VARIOQT_DESKTOP_IGC
        || rate == 5 || rate == 10
#endif
        ;
    return allowed;
}

bool FlightDataRouter::platformReplayPublication(ReplayPublication replay)
{
#ifdef VARIOQT_DESKTOP_IGC
    return replay == ReplayPublication::DesktopDevelopment && DesktopIgc::requested();
#else
    Q_UNUSED(replay);
    return false;
#endif
}

FlightDataRouter::ReplayPublication FlightDataRouter::platformSingletonPublication()
{
#ifdef VARIOQT_DESKTOP_IGC
    return DesktopIgc::requested() ? ReplayPublication::DesktopDevelopment : ReplayPublication::Disabled;
#else
    return ReplayPublication::Disabled;
#endif
}

#ifdef VARIOQT_DESKTOP_IGC
bool FlightDataRouter::desktopNoDataReady() const {
    if (!onOwnerThread() || !DesktopIgc::requested()
            || mReplayCapability!=ReplayPublication::DesktopDevelopment
            || mSession.state()!=FlightDataSession::State::LiveWaitingForFreshData
            || !mSession.replayRestorationPending() || !publicationOpen()
            || transitionPending() || publicationActive() || mResetting
            || mFrameState.lastCommit.commitId || !mPendingFrames.isEmpty()) return false;
    for (bool available : mAvailable) if (available) return false;
    return true; // all registered resets complete, zero measurements, effects inhibited
}


#endif
