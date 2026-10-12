#include "FlightLogManager.h"


FlightLogManager::FlightLogManager(QObject *parent) : QObject(parent)
{
#ifndef USE_MIPFLY_LOGGER
    connect(&AircraftManager::instance().takeoffDetect,
            &TakeoffDetect::takeoff,
            this,
            &FlightLogManager::doTakeoffLog);
#endif

    connect(&AircraftManager::instance().takeoffDetect,
            &TakeoffDetect::landed,
            this,
            &FlightLogManager::doLandLog);

    connect(&TaskManager::instance().task,
            &Task::tasktp,
            this,
            &FlightLogManager::doTurnPoint);
}


void FlightLogManager::doTakeoffLog() {
    flightLog.startLogging();
}

void FlightLogManager::doLandLog() {
    flightLog.stopLogging();
}

void FlightLogManager::doTurnPoint(int tpind) {
    flightLog.addFlightLogTurnpoint(tpind);


}
