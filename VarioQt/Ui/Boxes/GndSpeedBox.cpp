#include "GndSpeedBox.h"

#include <QString>
#include <QTimer>

#include "Avionics/AircraftManager.h"
#include "UnitsUtils/Speed.h"

GndSpeedBox::GndSpeedBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr) : BasicSpeedBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&GndSpeedBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void GndSpeedBox::refreshTimerTick()
{
    Speed s = AircraftManager::instance().aircraft.speed();
    setSpeed(s);
}
