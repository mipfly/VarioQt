#include "TaskTpRadiusBox.h"
#include "Avionics/AircraftManager.h"
#include "NavigationWaypoint/TaskManager.h"

TaskTpRadiusBox::TaskTpRadiusBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicDistanceBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskTpRadiusBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TaskTpRadiusBox::refreshTimerTick()
{
    if(AircraftManager::instance().flying())
    {
        Distance dist = Distance::fromMeters(TaskManager::instance().task.getNextTargetRadius());
        setDistance(dist);
    }
    else
    {
        setValue("--");
    }
}
