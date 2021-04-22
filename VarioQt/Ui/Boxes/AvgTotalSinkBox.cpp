#include "AvgTotalSinkBox.h"
#include "Avionics/VarioAverageManager.h"

AvgTotalSinkBox::AvgTotalSinkBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicVerticalSpeedBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&AvgTotalSinkBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void AvgTotalSinkBox::refreshTimerTick()
{
    setSpeed(VarioAverageManager::instance().average());
}
