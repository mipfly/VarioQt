#include "TaskSSSSpeedBox.h"
#include "NavigationWaypoint/TaskManager.h"

TaskSSSSpeedBox::TaskSSSSpeedBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicSpeedBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskSSSSpeedBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TaskSSSSpeedBox::refreshTimerTick()
{
    setSpeed(Speed::fromKilometersPerHour(TaskManager::instance().task.getSpeedToSSS()));
}
