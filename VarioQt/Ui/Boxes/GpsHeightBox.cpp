#include "GpsHeightBox.h"

#include "Avionics/AircraftManager.h"

GpsHeightBox::GpsHeightBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicHeightBox(uiDescriptor,parent)
{
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&GpsHeightBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void GpsHeightBox::refreshTimerTick()
{
    if (!(AircraftManager::instance().aircraft.available(FlightDataRouter::Field::GpsAltitude))) { setValue("--"); return; }
    setHeight(AircraftManager::instance().aircraft.gpsHeight());
}
