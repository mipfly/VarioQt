#include "HeadWindBox.h"

#include <QString>
#include <QTimer>

#include "Avionics/AircraftManager.h"
#include "UnitsUtils/Speed.h"

HeadWindBox::HeadWindBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr) : BasicSpeedBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&HeadWindBox::refreshTimerTick);
    mRefreshTimer.start(200);
    refreshTimerTick();
}

void HeadWindBox::refreshTimerTick()
{
    Speed s = AircraftManager::instance().aircraft.airSpeed.tas() -
            AircraftManager::instance().aircraft.speed();
    setSpeed(s);
}
