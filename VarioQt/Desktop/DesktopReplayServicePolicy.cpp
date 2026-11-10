#include "Application/ReplayService.h"
#if !defined(VARIOQT_DESKTOP) || defined(__arm__) || defined(__aarch64__)
#error Desktop service policy requires the native Desktop target
#endif
#ifdef VARIOQT_DESKTOP_IGC
#include "Desktop/DesktopIgc.h"
bool ReplayService::setDesktopRate(int rate) {
    if (mShutdown || !ownerThread() || !mDesktopCapability || !DesktopIgc::requested()
            || (rate != 1 && rate != 5 && rate != 10)) return false;
    if (mState == State::Playing || mState == State::Paused) {
        if (!mScheduler.setRate(rate)) return false;
    } else if (mState != State::Idle && mState != State::Loading && mState != State::Ready) return false;
    mDesktopRate = rate;
    notifyStatus(); return true;
}
#endif

void ReplayService::configurePlatformPlayback(Capability capability, bool matching, FlightDataRouter &router)
{
#ifdef VARIOQT_DESKTOP_IGC
    // A deferred native reset ACK may arrive after WaitingForLive stopped the
    // polling timer. Resume only when the actual no-data barrier is complete.
    connect(&router,&FlightDataRouter::publicationEligibilityChanged,this,[this] {
        if (!mShutdown && mWantStop && mRouter && mRouter->desktopNoDataReady()) mTimer.start();
    });
    // Reuse the same scheduler/exit handling. This grants no physical effects.
    mDesktopCapability = matching && DesktopIgc::requested()
        && capability == Capability::DesktopDevelopment
        && router.replayCapability() == FlightDataRouter::ReplayPublication::DesktopDevelopment;
    mProduction = mProduction || mDesktopCapability;
#else
    Q_UNUSED(capability);
    Q_UNUSED(matching);
    Q_UNUSED(router);
#endif
}

bool ReplayService::platformNoDataReady() const
{
#ifdef VARIOQT_DESKTOP_IGC
    return mRouter->desktopNoDataReady();
#else
    return false;
#endif
}

bool ReplayService::platformFixedRates() const
{
#ifdef VARIOQT_DESKTOP_IGC
    return mDesktopCapability;
#else
    return false;
#endif
}

bool ReplayService::applyPlatformRate()
{
#ifdef VARIOQT_DESKTOP_IGC
    return !mDesktopCapability || mScheduler.setRate(mDesktopRate);
#else
    return true;
#endif
}
