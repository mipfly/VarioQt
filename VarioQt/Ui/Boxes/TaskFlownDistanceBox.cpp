#include "TaskFlownDistanceBox.h"
#include "Avionics/AircraftManager.h"
#include "NavigationWaypoint/TaskManager.h"

TaskFlownDistanceBox::TaskFlownDistanceBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicDistanceBox(uiDescriptor,parent)
{
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskFlownDistanceBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TaskFlownDistanceBox::refreshTimerTick()
{
    if (!(TaskManager::instance().task.navigationAvailable())) { setValue("--"); return; }
    if(AircraftManager::instance().flying())
    {
        Distance dist = Distance::fromKiloMeters(TaskManager::instance().task.getDistFlown());
        setDistance(dist);
    }
    else
    {
        setValue("--");
    }
}
