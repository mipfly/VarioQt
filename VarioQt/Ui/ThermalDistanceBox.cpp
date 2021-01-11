#include "ThermalDistanceBox.h"
#include "Avionics/AircraftManager.h"

ThermalDistanceBox::ThermalDistanceBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicDistanceBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&ThermalDistanceBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void ThermalDistanceBox::refreshTimerTick()
{
    Distance dist = AircraftManager::instance().aircraft.coord().distanceSphere(AircraftManager::instance().lastLift.coordonate());
    if(dist.value()<5000)
        setDistance(dist);
    else
        setValue("--");
}
