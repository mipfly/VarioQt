#include "AircraftManager.h"
#include "Ui/Warning.h"

#include "QSettings"

AircraftManager::AircraftManager(QObject *parent) : QObject(parent),
    flightTrail(500)
{
    connect(&aircraft,&Aircraft::coordChanged,&lastLift,&LastLift::pushCoord);
    connect(&aircraft,&Aircraft::verticalSpeedChanged,&lastLift,&LastLift::pushVerticalSpeed);

    connect(&takeoffDetect,&TakeoffDetect::takeoff,this,&AircraftManager::doTakeoff);
    connect(&takeoffDetect,&TakeoffDetect::landed,this,&AircraftManager::doLand);

    QSettings settings;

    Coord c;
    c.setLat(settings.value("AircraftManager/LastLat",0).toDouble());
    c.setLon(settings.value("AircraftManager/LastLon",0).toDouble());
    aircraft.setCoord(c);
}

AircraftManager::~AircraftManager()
{
    QSettings settings;
    settings.setValue("AircraftManager/LastLat",aircraft.coord().getLat().toDouble());
    settings.setValue("AircraftManager/LastLon",aircraft.coord().getLon().toDouble());
}

bool AircraftManager::flying() const
{
    return mFlying;
}

void AircraftManager::doTakeoff()
{
    aircraft.doTakeoff();
    mFlying = true;
    Warning::showWarningSound(tr("INFO"),tr("Takeoff!"),5,"takeoff.wav");
}

void AircraftManager::doLand()
{
    mFlying = false;
    Warning::showWarningSound(tr("INFO"),tr("Landed!"),5,"landed.wav");
}
