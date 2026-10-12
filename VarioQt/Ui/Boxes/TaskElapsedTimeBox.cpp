#include "TaskElapsedTimeBox.h"

#include "Hardware/TimeManager.h"
#include "NavigationWaypoint/TaskManager.h"

TaskElapsedTimeBox::TaskElapsedTimeBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicTimeBox(uiDescriptor,parent)
{
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskElapsedTimeBox::refreshTimerTick);
    mRefreshTimer.start(500);
    setTime(QTime());
    refreshTimerTick();
}

void TaskElapsedTimeBox::refreshTimerTick()
{
    if (!TaskManager::instance().task.elapsedTimeAvailable()) { setValue("--"); return; }
    if(!TimeManager::instance().timeSet())
    {
        setTime(QTime());
        return;
    }
    setTime(TaskManager::instance().task.getElapsedTime());
}
