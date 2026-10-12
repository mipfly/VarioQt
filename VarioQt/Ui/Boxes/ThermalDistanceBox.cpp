#include "ThermalDistanceBox.h"
#include "Avionics/AircraftManager.h"

ThermalDistanceBox::ThermalDistanceBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicDistanceBox(uiDescriptor,parent)
{
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&ThermalDistanceBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void ThermalDistanceBox::refreshTimerTick()
{
    if (!(AircraftManager::instance().lastLift.available() && AircraftManager::instance().aircraft.available(FlightDataRouter::Field::Coordinate))) { setValue("--"); return; }
    Distance dist = AircraftManager::instance().aircraft.coord().distanceSphere(AircraftManager::instance().lastLift.coordonate());
    if(dist.value()<5000)
        setDistance(dist);
    else
        setValue("--");
}
