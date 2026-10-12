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
    if (!(TaskManager::instance().task.navigationAvailable() && AircraftManager::instance().aircraft.available(FlightDataRouter::Field::GpsAltitude))) { setValue("--"); return; }
    setHeight(Height::fromMeters(TaskManager::instance().task.getHeightGoal()));
}
