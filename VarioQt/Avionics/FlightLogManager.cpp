#include "FlightLogManager.h"



FlightLogManager::FlightLogManager(QObject *parent) : QObject(parent)
{
    connect(&AircraftManager::instance().takeoffDetect,
            &TakeoffDetect::takeoff,
            this,
            &FlightLogManager::doTakeoffLog);

    connect(&AircraftManager::instance().takeoffDetect,
            &TakeoffDetect::landed,
            this,
            &FlightLogManager::doLandLog);
}


void FlightLogManager::doTakeoffLog() {
    flightLog.startLogging();
}

void FlightLogManager::doLandLog() {
    flightLog.stopLogging();
}
