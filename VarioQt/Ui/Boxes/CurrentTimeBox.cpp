#include "CurrentTimeBox.h"

#include "Hardware/TimeManager.h"

CurrentTimeBox::CurrentTimeBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicTimeBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&CurrentTimeBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void CurrentTimeBox::refreshTimerTick()
{
    if(TimeManager::instance().timeSet())
    {
        setTime(QTime::currentTime());
    }
    else
    {
        setTime(QTime());
    }
}
