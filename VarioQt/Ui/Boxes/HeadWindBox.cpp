#include "HeadWindBox.h"

#include <QString>
#include <QTimer>

#include "Avionics/AircraftManager.h"
#include "UnitsUtils/Speed.h"

HeadWindBox::HeadWindBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr) : BasicSpeedBox(uiDescriptor,parent)
{
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&HeadWindBox::refreshTimerTick);
    mRefreshTimer.start(200);
    refreshTimerTick();
}

void HeadWindBox::refreshTimerTick()
{
    if (!(AircraftManager::instance().aircraft.airSpeed.tasAvailable() && AircraftManager::instance().aircraft.available(FlightDataRouter::Field::GroundSpeed))) { setValue("--"); return; }
    Speed s = AircraftManager::instance().aircraft.airSpeed.tas() -
            AircraftManager::instance().aircraft.speed();
    setSpeed(s);
}
