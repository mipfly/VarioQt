#include "TaskAverageSpeedBox.h"
#include "NavigationWaypoint/TaskManager.h"

TaskAverageSpeedBox::TaskAverageSpeedBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicSpeedBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskAverageSpeedBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TaskAverageSpeedBox::refreshTimerTick()
{
    setSpeed(Speed::fromKilometersPerHour(TaskManager::instance().task.getAverageSpeed()));
}
