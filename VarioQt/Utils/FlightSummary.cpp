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

#include "FlightSummary.h"
#include <qdebug.h>


FlightSummary::FlightSummary()
{

}


FlightSummary::FlightSummary(QJsonObject  jsonFlightSummar)
    : jsonFlightSummary(jsonFlightSummar),
      tpArray(jsonFlightSummar.value(FLTURNPOINTS).toArray())
{
}


void FlightSummary::newFlightSummary() {
    jsonFlightSummary = QJsonObject();
    tpArray = QJsonArray();
}

QTime FlightSummary::getFlightDuraton()
{

    if (this->getStartTime().length() < 10 || this->getLandingTime() < 10) { //Qtime format
        QTime qstarttime;
        QTime qfinishtime;

        if (this->getStartTime().length() > 10) {
            qstarttime = QDateTime().fromString(this->getStartTime()).time();

        } else {

            qstarttime = QTime().fromString(this->getStartTime());
        }
        if (this->getLandingTime().length() > 10) {
            qfinishtime = QDateTime().fromString(this->getLandingTime()).time();
        } else {
            qfinishtime = QTime().fromString(this->getLandingTime());
        }

        //qDebug( "qstarttime: %s", qPrintable(qstarttime.toString()));

        flightDuraton = QTime(0,0).addSecs(qstarttime.secsTo(qfinishtime));


    } else {

        QDateTime qstarttime;
        QDateTime qfinishtime;

        qstarttime = QDateTime().fromString(this->getStartTime());
        qfinishtime = QDateTime().fromString(this->getLandingTime());

        flightDuraton = QTime(0,0).addSecs(qstarttime.secsTo(qfinishtime));

    }

    return flightDuraton;
}


void FlightSummary::addTurnpoint(FlightTurnPoint *t_turnpoint)
{

     tpArray.append(t_turnpoint->jsonFlightTurnPoint);
     jsonFlightSummary[FLTURNPOINTS] = tpArray;

}


QString FlightSummary::getPilot()
{
    pilot ="";
    if (jsonFlightSummary.contains(FLPILOT) && jsonFlightSummary[FLPILOT].isString()) {
        pilot = jsonFlightSummary[FLPILOT].toString();
    }
    return pilot;
}

void FlightSummary::setPilot(const QString &value)
{
    pilot = value;
    if (pilot.length() > 0) {
        jsonFlightSummary[FLPILOT] = pilot;
    }

}

QString FlightSummary::getGliderType()
{
    gliderType = "";
    if (jsonFlightSummary.contains(FLGLIDERTYPE) && jsonFlightSummary[FLGLIDERTYPE].isString()) {
        gliderType = jsonFlightSummary[FLGLIDERTYPE].toString();
    }
    return gliderType;
}

void FlightSummary::setGliderType(const QString &value)
{
    gliderType = value;
    jsonFlightSummary[FLGLIDERTYPE] = gliderType;
}

QString FlightSummary::getGliderId()
{
    gliderId = "";
    if (jsonFlightSummary.contains(FLGLIDERID) && jsonFlightSummary[FLGLIDERID].isString()) {
        gliderId = jsonFlightSummary[FLGLIDERID].toString();
    }
    return gliderId;
}

void FlightSummary::setGliderId(const QString &value)
{
    gliderId = value;
    jsonFlightSummary[FLGLIDERID] = gliderId;
}

QString FlightSummary::getCompetitionId()
{
    gliderId = "";
    if (jsonFlightSummary.contains(FLCOMPETITIONID) && jsonFlightSummary[FLCOMPETITIONID].isString()) {
        competitionId = jsonFlightSummary[FLCOMPETITIONID].toString();
    }
    return competitionId;
}

void FlightSummary::setCompetitionId(const QString &value)
{
    competitionId = value;
    jsonFlightSummary[FLCOMPETITIONID] = competitionId;
}

QString FlightSummary::getCompetitionClass()
{
    competitionClass = "";
    if (jsonFlightSummary.contains(FLCOMPETITIONCLASS) && jsonFlightSummary[FLCOMPETITIONCLASS].isString()) {
        competitionClass = jsonFlightSummary[FLCOMPETITIONCLASS].toString();
    }
    return competitionClass;
}

void FlightSummary::setCompetitionClass(const QString &value)
{
    competitionClass = value;
    jsonFlightSummary[FLCOMPETITIONCLASS] = competitionClass;
}

double FlightSummary::getMaxClimb()
{
    maxClimb = 0;
    if (jsonFlightSummary.contains(FLMAXCLIMB) && jsonFlightSummary[FLMAXCLIMB].isDouble()) {
       maxClimb = jsonFlightSummary[FLMAXCLIMB].toDouble();
    }

    return maxClimb;
}

void FlightSummary::setMaxClimb(const double &value)
{
    int rnumber = value * 100; //round by 2 dec
    maxClimb = (double) rnumber/100;
    jsonFlightSummary[FLMAXCLIMB] = maxClimb;
}

qreal FlightSummary::getMaxSink()
{
    maxSink = 0;
    if (jsonFlightSummary.contains(FLMAXSINK) && jsonFlightSummary[FLMAXSINK].isDouble()) {
        maxSink = jsonFlightSummary[FLMAXSINK].toDouble();
    }
    return maxSink;
}

void FlightSummary::setMaxSink(const qreal &value)
{
    int rnumber = value * 100; //round by 2 dec
    maxSink = (double) rnumber/100;
    jsonFlightSummary[FLMAXSINK] = maxSink;
}

int FlightSummary::getMaxAltitude()
{

    maxAltitude = 0;
    if (jsonFlightSummary.contains(FLMAXALTITUDE) && jsonFlightSummary[FLMAXALTITUDE].isDouble()) {
        maxAltitude = jsonFlightSummary[FLMAXALTITUDE].toInt();
    }
    return maxAltitude;
}

void FlightSummary::setMaxAltitude(int value)
{
    maxAltitude = value;
    jsonFlightSummary[FLMAXALTITUDE] = maxAltitude;
}

int FlightSummary::getMaxAltitudeGain()
{
    maxAltitudeGain = 0;
    if (jsonFlightSummary.contains(FLMAXALTITUDEGAIN) && jsonFlightSummary[FLMAXALTITUDEGAIN].isDouble()) {
        maxAltitudeGain = jsonFlightSummary[FLMAXALTITUDEGAIN].toInt();
    }
    return maxAltitudeGain;
}

void FlightSummary::setMaxAltitudeGain(const int &value)
{
    maxAltitudeGain = value;
    if (maxAltitudeGain < 0) { maxAltitudeGain = 0;}
    jsonFlightSummary[FLMAXALTITUDEGAIN] = maxAltitudeGain;
}

int FlightSummary::getDistance()
{
    Distance = 0;
    if (jsonFlightSummary.contains(FLDISTANCE) && jsonFlightSummary[FLDISTANCE].isDouble()) {
        Distance = jsonFlightSummary[FLDISTANCE].toDouble();
    }
    return Distance;
}

void FlightSummary::setDistance(const int &value)
{
    Distance = value;
    jsonFlightSummary[FLDISTANCE] = Distance;
}

QString FlightSummary::getStartTime()
{
    startTime ="";
    if (jsonFlightSummary.contains(FLSTARTTIME) && jsonFlightSummary[FLSTARTTIME].isString()) {
        startTime = jsonFlightSummary[FLSTARTTIME].toString();
    }
    return startTime;
}

void FlightSummary::setStartTime(const QString &value)
{
    startTime = value;
    jsonFlightSummary[FLSTARTTIME] = startTime;
}

QString FlightSummary::getStartLocation()
{
    startLocation = "N/A";
    if (jsonFlightSummary.contains(FLSTARTLOCATION) && jsonFlightSummary[FLSTARTLOCATION].isString()) {
        startLocation = jsonFlightSummary[FLSTARTLOCATION].toString();
    }
    return startLocation;
}

void FlightSummary::setStartLocation(const QString &value)
{
    startLocation = value;
    jsonFlightSummary[FLSTARTLOCATION] = startLocation;
}

int FlightSummary::getStartAltitude()
{

    startAltitude = 0;
    if (jsonFlightSummary.contains(FLSTARTALTITUDE) && jsonFlightSummary[FLSTARTALTITUDE].isDouble()) {
        startAltitude = jsonFlightSummary[FLSTARTALTITUDE].toInt();
    }
    return startAltitude;
}

void FlightSummary::setStartAltitude(const int &value)
{
    startAltitude = value;
    jsonFlightSummary[FLSTARTALTITUDE] = startAltitude;
}

double FlightSummary::getStartLon()
{
    startLon=0;
    if (jsonFlightSummary.contains(FLSTARTLON) && jsonFlightSummary[FLSTARTLON].isDouble()) {
        startLon = jsonFlightSummary[FLSTARTLON].toDouble();
    }
    return startLon;
}

void FlightSummary::setStartLon(const double value)
{
    startLon = value;
    jsonFlightSummary[FLSTARTLON] = startLon;
}

double FlightSummary::getStartLat()
{
    startLat=0;
    if (jsonFlightSummary.contains(FLSTARTLAT) && jsonFlightSummary[FLSTARTLAT].isDouble()) {
        startLat = jsonFlightSummary[FLSTARTLAT].toDouble();
    }
    return startLat;
}

void FlightSummary::setStartLat(const double value)
{
    startLat = value;
    jsonFlightSummary[FLSTARTLAT] = startLat;
}

QString FlightSummary::getLandingTime()
{

    landingTime = "";
    if (jsonFlightSummary.contains(FLLANDINGTIME) && jsonFlightSummary[FLLANDINGTIME].isString()) {
        landingTime = jsonFlightSummary[FLLANDINGTIME].toString();
    }
    return landingTime;
}

void FlightSummary::setLandingTime(const QString &value)
{
    landingTime = value;
    jsonFlightSummary[FLLANDINGTIME] = landingTime;
}

QString FlightSummary::getLandingLocation()
{
    landingLocation ="N/A";
    if (jsonFlightSummary.contains(FLLANDINGLOCATION) && jsonFlightSummary[FLLANDINGLOCATION].isString()) {
        landingLocation = jsonFlightSummary[FLLANDINGLOCATION].toString();
    }
    return landingLocation;
}

void FlightSummary::setLandingLocation(const QString &value)
{
    landingLocation = value;
    jsonFlightSummary[FLLANDINGLOCATION] = landingLocation;
}

int FlightSummary::getLandingAltitude()
{
    landingAltitude = 0;
    if (jsonFlightSummary.contains(FLLANDINGALTITUDE) && jsonFlightSummary[FLLANDINGALTITUDE].isDouble()) {
        landingAltitude = jsonFlightSummary[FLLANDINGALTITUDE].toInt();
    }
    return landingAltitude;
}

void FlightSummary::setLandingAltitude(const int &value)
{
    landingAltitude = value;
    jsonFlightSummary[FLLANDINGALTITUDE] = landingAltitude;
}

double FlightSummary::getLandingLon()
{

    landingLon= 0;
    if (jsonFlightSummary.contains(FLLANDINGLON) && jsonFlightSummary[FLLANDINGLON].isDouble()) {
        landingLon = jsonFlightSummary[FLLANDINGLON].toInt();
    }
    return landingLon;
}

void FlightSummary::setLandingLon(const double value)
{
    landingLon = value;
    jsonFlightSummary[FLLANDINGLON] = landingLon;
}

double FlightSummary::getLandingLat()
{
    landingLat = 0;
    if (jsonFlightSummary.contains(FLLANDINGLAT) && jsonFlightSummary[FLLANDINGLAT].isDouble()) {
        landingLat = jsonFlightSummary[FLLANDINGLAT].toDouble();
    }
    return landingLat;
}

void FlightSummary::setLandingLat(const double value)
{
    landingLat = value;
    jsonFlightSummary[FLLANDINGLAT] = landingLat;
}

std::string FlightSummary::getJsonFlightSummaryString()
{


     QJsonDocument flightSummarydoc(jsonFlightSummary);

     return flightSummarydoc.toJson().toStdString();


}




