#include "TaskGoalDistanceBox.h"
#include "Avionics/AircraftManager.h"
#include "NavigationWaypoint/TaskManager.h"

TaskGoalDistanceBox::TaskGoalDistanceBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicDistanceBox(uiDescriptor,parent)
{
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskGoalDistanceBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TaskGoalDistanceBox::refreshTimerTick()
{
    if (!(TaskManager::instance().task.navigationAvailable())) { setValue("--"); return; }
    if(AircraftManager::instance().flying())
    {
        Distance dist = Distance::fromKiloMeters(TaskManager::instance().task.getDistGoal());
        setDistance(dist);
    }
    else
    {
        setValue("--");
    }
}
