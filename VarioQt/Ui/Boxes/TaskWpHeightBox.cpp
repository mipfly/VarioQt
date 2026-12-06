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
    int heightMeters = 0;
    if (!TaskManager::instance().task.tryGetHeightWp(heightMeters)) {
        setValue("--");
        return;
    }
    setHeight(Height::fromMeters(heightMeters));
}
