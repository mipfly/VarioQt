#include "TakeoffHeightDifferenceBox.h"
#include "Avionics/AircraftManager.h"

#include <QDebug>

TakeoffHeightDifferenceBox::TakeoffHeightDifferenceBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicHeightBox(uiDescriptor,parent)
{
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&TakeoffHeightDifferenceBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TakeoffHeightDifferenceBox::refreshTimerTick()
{
    if (!(AircraftManager::instance().aircraft.takeoffHeightAvailable() && AircraftManager::instance().aircraft.available(FlightDataRouter::Field::GpsAltitude))) { setValue("--"); return; }
    if(AircraftManager::instance().flying())
    {
            Height h = AircraftManager::instance().aircraft.gpsHeight() - AircraftManager::instance().aircraft.takeoffHeight();
        setHeight(h);
    }
    else
        setValue("--");
}
