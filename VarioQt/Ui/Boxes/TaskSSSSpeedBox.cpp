#include "TaskSSSSpeedBox.h"
#include "NavigationWaypoint/TaskManager.h"

TaskSSSSpeedBox::TaskSSSSpeedBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicSpeedBox(uiDescriptor,parent)
{
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskSSSSpeedBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TaskSSSSpeedBox::refreshTimerTick()
{
    if (!(TaskManager::instance().task.navigationAvailable())) { setValue("--"); return; }
    setSpeed(Speed::fromKilometersPerHour(TaskManager::instance().task.getSpeedToSSS()));
}
