#include "AvgClimbBox.h"
#include "Avionics/VarioAverageManager.h"

AvgClimbBox::AvgClimbBox(UiElementDescriptor uiDescriptor, QWidget *parent) : MagicBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&AvgClimbBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void AvgClimbBox::refreshTimerTick()
{
    setValue(QString::number(VarioAverageManager::instance().average().value(),'f',1));
}
