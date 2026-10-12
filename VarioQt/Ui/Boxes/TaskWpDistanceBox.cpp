#include "TaskWpDistanceBox.h"
#include "Avionics/AircraftManager.h"
#include "NavigationWaypoint/TaskManager.h"

TaskWpDistanceBox::TaskWpDistanceBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicDistanceBox(uiDescriptor,parent)
{
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskWpDistanceBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TaskWpDistanceBox::refreshTimerTick()
{
    if (!(TaskManager::instance().task.navigationAvailable())) { setValue("--"); return; }
    if(AircraftManager::instance().flying())
    {
        Distance dist = Distance::fromKiloMeters(TaskManager::instance().task.getDistWp());
        setDistance(dist);
    }
    else
    {
        setValue("--");
    }
}
