#include "Avionics/AircraftManager.h"
#include "TaskWpHeightBox.h"

#include "NavigationWaypoint/TaskManager.h"

TaskWpHeightBox::TaskWpHeightBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicHeightBox(uiDescriptor,parent)
{
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskWpHeightBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TaskWpHeightBox::refreshTimerTick()
{
    if (!(TaskManager::instance().task.navigationAvailable() && AircraftManager::instance().aircraft.available(FlightDataRouter::Field::GpsAltitude))) { setValue("--"); return; }
    setHeight(Height::fromMeters(TaskManager::instance().task.getHeightWp()));
}
