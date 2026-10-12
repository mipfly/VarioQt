#include "TrueAirSpeedBox.h"

#include <QString>
#include <QTimer>

#include "Avionics/AircraftManager.h"
#include "UnitsUtils/Speed.h"

TrueAirSpeedBox::TrueAirSpeedBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr) : BasicSpeedBox(uiDescriptor,parent)
{
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&TrueAirSpeedBox::refreshTimerTick);
    mRefreshTimer.start(200);
    refreshTimerTick();
}

void TrueAirSpeedBox::refreshTimerTick()
{
    if (!(AircraftManager::instance().aircraft.airSpeed.tasAvailable())) { setValue("--"); return; }
    Speed s = AircraftManager::instance().aircraft.airSpeed.tas();
    setSpeed(s);
}
