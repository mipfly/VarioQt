#include "TaskWpCenterDistanceBox.h"
#include "Avionics/AircraftManager.h"
#include "NavigationWaypoint/TaskManager.h"

TaskWpCenterDistanceBox::TaskWpCenterDistanceBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicDistanceBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskWpCenterDistanceBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TaskWpCenterDistanceBox::refreshTimerTick()
{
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
