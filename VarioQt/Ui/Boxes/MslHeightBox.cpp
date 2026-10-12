#include "MslHeightBox.h"

#include "Avionics/AircraftManager.h"

MslHeightBox::MslHeightBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicHeightBox(uiDescriptor,parent)
{
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&MslHeightBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void MslHeightBox::refreshTimerTick()
{
    if (!(AircraftManager::instance().aircraft.available(FlightDataRouter::Field::BarometricAltitude))) { setValue("--"); return; }
    setHeight(AircraftManager::instance().aircraft.mslHeight());
}
