#include "TaskWpCenterDistanceBox.h"
#include "Avionics/AircraftManager.h"
#include "NavigationWaypoint/TaskManager.h"

TaskWpCenterDistanceBox::TaskWpCenterDistanceBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicDistanceBox(uiDescriptor,parent)
{
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskWpCenterDistanceBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TaskWpCenterDistanceBox::refreshTimerTick()
{
    if (!(TaskManager::instance().task.navigationAvailable())) { setValue("--"); return; }
    if(AircraftManager::instance().flying())
    {
        Distance dist = Distance::fromKiloMeters(TaskManager::instance().task.getDistWp(true));
        setDistance(dist);
    }
    else
    {
        setValue("--");
    }
}
