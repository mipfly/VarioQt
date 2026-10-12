#include "ElapsedTimeBox.h"

#include "Hardware/TimeManager.h"
#include "Avionics/AircraftManager.h"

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
        int seconds = AircraftManager::instance().aircraft.takeoffTime().secsTo(QTime::currentTime());
        setTime(QTime(0,0).addSecs(seconds));
    }
    else
    {
        int seconds = AircraftManager::instance().aircraft.takeoffTime().secsTo(
                    AircraftManager::instance().aircraft.landTime()
                    );
        setTime(QTime(0,0).addSecs(seconds));
    }
}
