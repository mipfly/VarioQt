#include "GpsHeightBox.h"

#include "Avionics/AircraftManager.h"

GpsHeightBox::GpsHeightBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicHeightBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&GpsHeightBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void GpsHeightBox::refreshTimerTick()
{
    setHeight(AircraftManager::instance().aircraft.gpsHeight());
}
