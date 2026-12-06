#include "Avionics/AircraftManager.h"
#include "TaskGoalHeightBox.h"

#include "NavigationWaypoint/TaskManager.h"

TaskGoalHeightBox::TaskGoalHeightBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicHeightBox(uiDescriptor,parent)
{
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskGoalHeightBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TaskGoalHeightBox::refreshTimerTick()
{
    int heightMeters = 0;
    if (!TaskManager::instance().task.tryGetHeightGoal(heightMeters)) {
        setValue("--");
        return;
    }
    setHeight(Height::fromMeters(heightMeters));
}
