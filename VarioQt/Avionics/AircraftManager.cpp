#include "AircraftManager.h"

AircraftManager::AircraftManager(QObject *parent) : QObject(parent)
{
    connect(&aircraft,&Aircraft::coordChanged,&lastLift,&LastLift::pushCoord);
    connect(&aircraft,&Aircraft::verticalSpeedChanged,&lastLift,&LastLift::pushVerticalSpeed);
}

void AircraftManager::doTakeoff()
{

}

void AircraftManager::doLand()
{

}
