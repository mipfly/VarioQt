#include "Avionics/AircraftManager.h"
#include "TaskWpGlideBox.h"

#include <QString>
#include <QTimer>

#include "NavigationWaypoint/TaskManager.h"

TaskWpGlideBox::TaskWpGlideBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr) : MagicBox(uiDescriptor,parent)
{
    enableNumericTypography();
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskWpGlideBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TaskWpGlideBox::refreshTimerTick()
{
    if (!(TaskManager::instance().task.navigationAvailable() && AircraftManager::instance().aircraft.available(FlightDataRouter::Field::GpsAltitude))) { setValue("--"); return; }
    float glide = TaskManager::instance().task.getGlideWp();
    if(glide < 100 && glide > 0) {
        setNumericState(glide);
        setValue(QString::number(glide,'f',1));
    }
    else setValue("--");
}
