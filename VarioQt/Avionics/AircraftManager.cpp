#include "AircraftManager.h"

AircraftManager::AircraftManager(QObject *parent) : QObject(parent)
{
    connect(&aircraft,&Aircraft::coordChanged,&lastLift,&LastLift::pushCoord);
}
