#include "Avionics/FlightDataSession.h"
/*
VarioQt
Copyright (C) 2019  SC TechSwarm SRL

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "FlightLog.h"
#include <QSettings>
#include <QtDebug>
#include "Application/UserData.h"
#include "AircraftManager.h"
#include "VarioAverageManager.h"
#include "GlideManager.h"
#include "NavigationWaypoint/TaskManager.h"
#include "Utils/FlightSummaryLog.h"

FlightSummaryLog flightsummarylog;
FlightSummary flightsummary;
QSettings settings;



void FlightLog::startLogging(const QString &igcPath) {
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;

    if (isLogging) return;
#ifdef USE_MIPFLY_LOGGER
    if (igcPath.isEmpty()) return;
#endif

    flightsummary.newFlightSummary();
    logTime = qdatetime.currentDateTime();

    QString name = UserData::name();
    flightsummary.setPilot(name);
    flightsummary.setStartTime(qdatetime.currentDateTime().toString());
    flightsummary.setStartLocation("N/A"); //TODO
    flightsummary.setStartLat(AircraftManager::instance().aircraft.coord().getLat().toDouble());
    flightsummary.setStartLon(AircraftManager::instance().aircraft.coord().getLon().toDouble());
    flightsummary.setStartAltitude(AircraftManager::instance().aircraft.gpsHeight().toMeters());
    if (!flightsummarylog.newflightsummarylog(&flightsummary, igcPath)) return;
    isLogging = true;
    writeSummaryLog();

}

void FlightLog::stopLogging() {
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;

    if (!isLogging) return;

    flightsummary.setLandingTime(qdatetime.currentDateTime().toString());
    flightsummary.setLandingLocation("N/A");
    flightsummary.setLandingLat(AircraftManager::instance().aircraft.coord().getLat().toDouble());
    flightsummary.setLandingLon(AircraftManager::instance().aircraft.coord().getLon().toDouble());
    flightsummary.setLandingAltitude(AircraftManager::instance().aircraft.gpsHeight().toMeters());

    flightsummary.setMaxAltitudeGain( AircraftManager::instance().aircraft.maxGpsHeight().toMeters() - AircraftManager::instance().aircraft.takeoffHeight().toMeters());
    flightsummary.setMaxAltitude(AircraftManager::instance().aircraft.maxGpsHeight().toMeters());
    flightsummary.setMaxClimb( VarioAverageManager::instance().averageMax().toKilometersPerHour()*27.778);
    flightsummary.setMaxSink(VarioAverageManager::instance().averageMin().toKilometersPerHour()*27.778);

    flightsummary.setDistance( AircraftManager::instance().aircraft.coord().distanceSphere(AircraftManager::instance().aircraft.takeoffCoord()).toMeters());
    writeSummaryLog();
    isLogging = false;


    //totalPathLength
}


void FlightLog::addFlightLogTurnpoint(int tpIndex){
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;

    if (!isLogging) return;

    FlightTurnPoint turnpoint;
    turnpoint.setTurnPointNumber(tpIndex);
    turnpoint.setTurnPointType(TaskManager::instance().task.getTurnpointTypeStr(tpIndex));
    turnpoint.setTurnPointName(TaskManager::instance().task.getTurnPoints()[tpIndex].getWaypoint().name());
    turnpoint.setTurnPointTime(qdatetime.currentDateTime().toString());
    turnpoint.setTurnPointAltitude(AircraftManager::instance().aircraft.gpsHeight().toMeters());
    turnpoint.setTurnPointLocation("N/A");
    turnpoint.setTurnPointLat(AircraftManager::instance().aircraft.coord().getLat().toDouble());
    turnpoint.setTurnPointLon(AircraftManager::instance().aircraft.coord().getLon().toDouble());
    flightsummary.addTurnpoint(&turnpoint);
    writeSummaryLog();


}


void FlightLog::writeSummaryLog() {
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
    flightsummarylog.writeSummaryLogFile(&flightsummary);
}


void FlightLog::doLog() {
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;

    QDateTime logTimePassed = qdatetime.currentDateTime();

    if (logTime.msecsTo(logTimePassed) >= 30000)  {
        logTime = qdatetime.currentDateTime();

        if (isLogging) {
            writeSummaryLog();
        }

    }

}
