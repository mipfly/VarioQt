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

    connect(&TaskManager::instance().task,
            SIGNAL(&Task::tasktp(int)),
            this,
            SLOT(&FlightLogManager::doTurnPoint(int)));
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
