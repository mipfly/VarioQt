#include "TaskTimeGateBox.h"

#include "Hardware/TimeManager.h"
#include "NavigationWaypoint/TaskManager.h"

TaskTimeGateBox::TaskTimeGateBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicTimeBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskTimeGateBox::refreshTimerTick);
    mRefreshTimer.start(500);
    setTime(QTime());
    refreshTimerTick();
}

void TaskTimeGateBox::refreshTimerTick()
{
    if(!TimeManager::instance().timeSet())
    {
        setTime(QTime());
        return;
    }
    setTime(TaskManager::instance().task.getNextTimeGate());
}
