#include "AircraftManager.h"
#include "Ui/Warning.h"

AircraftManager::AircraftManager(QObject *parent) : QObject(parent),
    flightTrail(500)
{
    connect(&aircraft,&Aircraft::coordChanged,&lastLift,&LastLift::pushCoord);
    connect(&aircraft,&Aircraft::verticalSpeedChanged,&lastLift,&LastLift::pushVerticalSpeed);

    connect(&takeoffDetect,&TakeoffDetect::takeoff,this,&AircraftManager::doTakeoff);
    connect(&takeoffDetect,&TakeoffDetect::landed,this,&AircraftManager::doLand);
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
