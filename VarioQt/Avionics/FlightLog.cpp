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

#include "Utils/FlightSummaryLog.h"

FlightSummaryLog flightsummarylog;
FlightSummary flightsummary;
QSettings settings;



void FlightLog::startLogging() {

    flightsummary.newFlightSummary();
    isLogging = true;
    logTime = qdatetime.currentDateTime();


    QString name = UserData::name();
    flightsummary.setPilot(name);
    flightsummary.setStartTime(qdatetime.currentDateTime().toString());
    flightsummary.setStartLocation("N/A"); //TODO

   // flightsummary.setStartLat(AircraftManager::instance().aircraft.coord().getLatStr());
   // flightsummary.setStartLon(AircraftManager::instance().aircraft.coord().getLonStr());
    flightsummary.setStartAltitude(AircraftManager::instance().aircraft.gpsHeight().toMeters());
    //startCoord = gpsParser.coord();
    flightsummarylog.newflightsummarylog(&flightsummary);
    writeSummaryLog();

}

void FlightLog::stopLogging() {

    flightsummary.setLandingTime(qdatetime.currentDateTime().toString());
    flightsummary.setLandingLocation("N/A");
    //flightsummary.setLandingLat(gpsParser.getLatitudeE7());
    //flightsummary.setLandingLon(gpsParser.getLongitudeE7());
    flightsummary.setLandingAltitude(AircraftManager::instance().aircraft.gpsHeight().toMeters());

    flightsummary.setMaxAltitudeGain( AircraftManager::instance().aircraft.maxGpsHeight().toMeters() - AircraftManager::instance().aircraft.takeoffHeight().toMeters());
    flightsummary.setMaxAltitude(AircraftManager::instance().aircraft.maxGpsHeight().toMeters());
    flightsummary.setMaxClimb( VarioAverageManager::instance().averageMax().toKilometersPerHour()*27.778);
    flightsummary.setMaxSink(VarioAverageManager::instance().averageMin().toKilometersPerHour()*27.778);


    //flightsummary.setDistance( (double) startCoord.distanceKm(gpsParser.coord())*1000);
    writeSummaryLog();

    isLogging = false;
}

void FlightLog::setTempSummaryLog() {
    /*
    flightsummary.setLandingTime(qdatetime.currentDateTime().toString());
    flightsummary.setMaxAltitudeGain(flightsummary.getMaxAltitude() - flightsummary.getStartAltitude());
    flightsummary.setDistance( (double) startCoord.distanceKm(gpsParser.coord())*1000);
    */

}

void FlightLog::updateSummaryLog() {
/*
    if (isLogging) {
        if (vComp->getAverageCmps() > flightsummary.getMaxClimb() ) {
            flightsummary.setMaxClimb( vComp->getAverageCmps());
        }

        if (vComp->getAverageCmps() < flightsummary.getMaxSink() ) {
            flightsummary.setMaxSink(vComp->getAverageCmps());
        }

        if (varioParser.getBaroHeight() > flightsummary.getMaxAltitude()) {
            flightsummary.setMaxAltitude(varioParser.getBaroHeight());
        }

    }
*/
}

void FlightLog::addFlightLogTurnpoint(int tpIndex){
    //we are in a different thread so we need to get a new pointer
    /*
    Task *t_task = VarioQt::instance().getTask();
    QList<TurnPoint> tp = t_task->getTurnPoints();

    FlightTurnPoint turnpoint;
    turnpoint.setTurnPointNumber(tpIndex);
    turnpoint.setTurnPointType(t_task->getTurnpointTypeStr(tpIndex));
    turnpoint.setTurnPointName(tp[tpIndex].getWaypoint().name());
    turnpoint.setTurnPointTime(qdatetime.currentDateTime().toString());
    turnpoint.setTurnPointAltitude(varioParser.getBaroHeight());
    turnpoint.setTurnPointLocation("N/A");
    turnpoint.setTurnPointLat(gpsParser.getLatitudeE7());
    turnpoint.setTurnPointLon(gpsParser.getLongitudeE7());
    flightsummary.addTurnpoint(&turnpoint);

*/
}


void FlightLog::writeSummaryLog() {
    flightsummarylog.writeSummaryLogFile(&flightsummary);
}


void FlightLog::doLog() {

    QDateTime logTimePassed = qdatetime.currentDateTime();

    if (logTime.msecsTo(logTimePassed) >= 30000)  {
        logTime = qdatetime.currentDateTime();


        updateSummaryLog();


        if (isLogging) {
            setTempSummaryLog();
            writeSummaryLog();
        }

    }

}
