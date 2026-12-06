#include "ElapsedTimeBox.h"

#include "Hardware/TimeManager.h"
#include "Avionics/AircraftManager.h"
#ifdef VARIOQT_DESKTOP
#include "Desktop/DesktopSimClock.h"
#endif

ElapsedTimeBox::ElapsedTimeBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicTimeBox(uiDescriptor,parent)
{
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&ElapsedTimeBox::refreshTimerTick);
    mRefreshTimer.start(500);
    setTime(QTime());
    refreshTimerTick();
}

void ElapsedTimeBox::refreshTimerTick()
{
    if (!(AircraftManager::instance().aircraft.takeoffMetadataAvailable())) { setValue("--"); return; }
    if(!TimeManager::instance().timeSet())
    {
        setTime(QTime());
        return;
    }
    if(AircraftManager::instance().flying())
    {
        QTime now = QTime::currentTime();
#ifdef VARIOQT_DESKTOP
        if (DesktopSimClock::instance().isActive())
            now = DesktopSimClock::instance().currentLocalTime();
#endif
        int seconds = AircraftManager::instance().aircraft.takeoffTime().secsTo(now);
        if (seconds < 0) seconds += 86400;
        setTime(QTime(0,0).addSecs(seconds));
    }
    else
    {
        int seconds = AircraftManager::instance().aircraft.takeoffTime().secsTo(
                    AircraftManager::instance().aircraft.landTime()
                    );
        if (seconds < 0) seconds += 86400;
        setTime(QTime(0,0).addSecs(seconds));
    }
}
