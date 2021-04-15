#include "TakeoffDistanceBox.h"
#include "Avionics/AircraftManager.h"

TakeoffDistanceBox::TakeoffDistanceBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicDistanceBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&TakeoffDistanceBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TakeoffDistanceBox::refreshTimerTick()
{
    if(AircraftManager::instance().takeoffExists())
    {
        Distance dist = AircraftManager::instance().aircraft.coord().distanceSphere(AircraftManager::instance().aircraft.takeoffCoord());
        setDistance(dist);
    }
    else
    {
        setValue("--");
    }
}
