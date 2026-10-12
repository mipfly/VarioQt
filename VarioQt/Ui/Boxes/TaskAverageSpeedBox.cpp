#include "TaskAverageSpeedBox.h"
#include "NavigationWaypoint/TaskManager.h"
#include "Hardware/TimeManager.h"

TaskAverageSpeedBox::TaskAverageSpeedBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicSpeedBox(uiDescriptor,parent)
{
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskAverageSpeedBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TaskAverageSpeedBox::refreshTimerTick()
{
    float average;
    if (!TimeManager::instance().timeSet()
            || !TaskManager::instance().task.tryGetAverageSpeed(average)) { setValue("--"); return; }
    setSpeed(Speed::fromKilometersPerHour(average));
}
