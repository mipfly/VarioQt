#include "AvgTotalClimbBox.h"
#include "Avionics/VarioAverageManager.h"

AvgTotalClimbBox::AvgTotalClimbBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicVerticalSpeedBox(uiDescriptor,parent)
{
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&AvgTotalClimbBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void AvgTotalClimbBox::refreshTimerTick()
{
    if (!(VarioAverageManager::instance().climbAvailable())) { setValue("--"); return; }
    setSpeed(VarioAverageManager::instance().averageClimb());
}
