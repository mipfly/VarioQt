#include "Avionics/AircraftManager.h"
#include "TaskGoalGlideBox.h"

#include <QString>
#include <QTimer>

#include "NavigationWaypoint/TaskManager.h"

TaskGoalGlideBox::TaskGoalGlideBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr) : MagicBox(uiDescriptor,parent)
{
    enableNumericTypography();
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskGoalGlideBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TaskGoalGlideBox::refreshTimerTick()
{
    if (!(TaskManager::instance().task.navigationAvailable() && AircraftManager::instance().aircraft.available(FlightDataRouter::Field::GpsAltitude))) { setValue("--"); return; }
    float glide = TaskManager::instance().task.getGlideGoal();
    if(glide < 100 && glide > 0) {
        setNumericState(glide);
        setValue(QString::number(glide,'f',1));
    }
    else setValue("--");
}
