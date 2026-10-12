#include "AvgClimbBox.h"
#include "Avionics/VarioAverageManager.h"

AvgClimbBox::AvgClimbBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicVerticalSpeedBox(uiDescriptor,parent)
{
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&AvgClimbBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void AvgClimbBox::refreshTimerTick()
{
    if (!(VarioAverageManager::instance().available())) { setValue("--"); return; }
    setSpeed(VarioAverageManager::instance().average());
}
