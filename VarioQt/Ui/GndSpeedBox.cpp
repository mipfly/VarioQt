#include "GndSpeedBox.h"

#include <QString>
#include <QTimer>

#include "Avionics/AircraftManager.h"
#include "UnitsUtils/Speed.h"

GndSpeedBox::GndSpeedBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr) : MagicBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&GndSpeedBox::refreshTimerTick);
    mRefreshTimer.start(500);
}

void GndSpeedBox::refreshTimerTick()
{
    Speed s = AircraftManager::instance().aircraft.speed();
    if(mUiElementDescriptor.baseUnit == "knots")
    {
        setValue(QString::number(s.toKnots(),'f',0));
    }
    else if(mUiElementDescriptor.baseUnit == "mi/h")
    {
        setValue(QString::number(s.toMilesPerHour(),'f',0));
    }
    else
    {
        setValue(QString::number(s.toKilometersPerHour(),'f',0));
    }
}
