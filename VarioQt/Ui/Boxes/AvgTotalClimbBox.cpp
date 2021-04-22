#include "AvgTotalClimbBox.h"
#include "Avionics/VarioAverageManager.h"

AvgTotalClimbBox::AvgTotalClimbBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicVerticalSpeedBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&AvgTotalClimbBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void AvgTotalClimbBox::refreshTimerTick()
{
    setSpeed(VarioAverageManager::instance().averageClimb());
}
