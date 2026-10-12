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

#include <sstream>
#include <iomanip>
#include <iostream>
#include <cstring>
#include <string>
#include <cstdio>
#include <iomanip>


#include <QtDebug>
#include <QSettings>
#include <QFile>
#include <QTextStream>
#include <QThread>

#include "IGC/IgcParser.h"
#include "FlightSummaryLog.h"
#include "FlightSummary.h"
#include "Application/VarioQSettings.h"

static const std::string BASELOGPATH (".");

bool FlightSummaryLog::newflightsummarylog(FlightSummary *flightsummary, const QString &igcPath)
{
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return false;
    mLiveRecordingSummary = true;
    if (!igcPath.isEmpty()) {
        if (!igcPath.endsWith(".IGC")) return false;
        const QString jsonPath = igcPath.left(igcPath.size() - 4) + ".json";
        QFile summaryFile(jsonPath);
        if (!summaryFile.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
            qWarning() << "Cannot create live flight summary:" << jsonPath;
            return false;
        }
        summaryFile.close();
        flightsummary->filename = jsonPath.toStdString();
        return true;
    }
#ifdef USE_MIPFLY_LOGGER
    // Production must never fall back to an independently generated basename.
    return false;
#else
    std::string ext = "json";
    evalFlightNumber("IGC");
    flightsummary->filename = getLogFilePath(ext);


    if (summarylogfs.is_open()) {
        summarylogfs.close();
    }

    summarylogfs.open(flightsummary->filename);

    if(!summarylogfs) {
        std::cerr << "error opening Log summary file for writing: " << flightsummary->filename << std::endl;
        perror("ostream::open ");
        return false;
    }

    summarylogfs.close();
    return true;
#endif
}

FlightSummary FlightSummaryLog::getFlightSummaryLog(QString filename) {

    QString val;
    QFile jsonfile;
    jsonfile.setFileName(filename);
    jsonfile.open(QIODevice::ReadOnly | QIODevice::Text);
    val = jsonfile.readAll();
    jsonfile.close();
    qWarning() << val;
    QJsonDocument d = QJsonDocument::fromJson(val.toUtf8());
    return FlightSummary(d.object());

}

static std::string filenameDate() {
    time_t now = time(NULL);
    struct tm *time = localtime(&now);
    char buff[11];
    sprintf(buff, "%.4d-%.2d-%.2d", time->tm_year + 1900, time->tm_mon + 1, time->tm_mday);
    return std::string(buff);
}

void FlightSummaryLog::writeSummaryLogFile(FlightSummary *flightsummary) {
    if (mLiveRecordingSummary && !FlightDataSession::instance().allowsFlightSideEffects()) return;

    if (summarylogfs.is_open()) {
        summarylogfs.close();
    }

    summarylogfs.open(flightsummary->filename, std::ofstream::out | std::ofstream::trunc);

    if(summarylogfs) {

        summarylogfs << flightsummary->getJsonFlightSummaryString();
        summarylogfs.close();
    }

}


std::string FlightSummaryLog::getLogFilePath(std::string extention) {
    std::ostringstream ss;
    ss << BASELOGPATH << "/flights/" << filenameDate();
    ss << '-';
/*
        const Vario::Location &crtLoc = LocationsService().currentLocation();

        if (!crtLoc.name.isEmpty()) {
            QByteArray ba = crtLoc.name.toLocal8Bit();
            ss << ba.data();
        } else {
        */

            ss << "NO-LOCATION";
     //   }


    ss << '-' << getFlightNumberStr() << "." << extention;

     return ss.str();

}


std::string FlightSummaryLog::getFlightNumberStr() {
    if (flightNumber <= 9 || flightNumber > 35)
        return std::to_string(flightNumber);
    else {
        char c = flightNumber + 55;
        return std::string(&c);
    }
}

void FlightSummaryLog::evalFlightNumber(std::string extention)
{
    flightNumber = 1;
    while(std::ifstream(getLogFilePath(extention).c_str())) {
        flightNumber++;
    }
    //flightNumber --; //if new IGC file allready exist
}


/*
void FlightSummaryLog::createDirIfNotExists() {
    std::ostringstream ss;
    ss << BASELOGPATH << "/flights";

    if (mkdirIfNotExists(ss.str()) < 0) {
        char *errnoDesc = strerror(errno);
        qCritical("error creating directory %s (%s)", ss.str().c_str(), errnoDesc);
    }

    if (mkdirIfNotExists(ss.str()) < 0) {
        char *errnoDesc = strerror(errno);
        qCritical("error creating directory %s (%s)", ss.str().c_str(), errnoDesc);
    }

    ss << '/' << timestampStr();

    if (mkdirIfNotExists(ss.str()) < 0) {
        char *errnoDesc = strerror(errno);
        qCritical("error creating directory %s (%s)", ss.str().c_str(), errnoDesc);
    }
}
*/

bool FlightSummaryLog::flightSummaryigc(QString filePath, QString jsonfile) const{
    QTime t(0,0,0,0);
    igcParser igcP(filePath);
    igcP.parse();

        FlightSummary flightsummary;
        flightsummary.filename = jsonfile.toStdString();


        if (igcP.igcLogEntrys.isEmpty()) {
            return false;
        } else {
            int startTimeSecOfDay = (igcP.igcLogEntrys.first().snapTime).hour() * 3600 +
                    (igcP.igcLogEntrys.first().snapTime).minute() * 60 +
                    (igcP.igcLogEntrys.first().snapTime).second();
            int endTimeSecOfDay = (igcP.igcLogEntrys.last().snapTime).hour() * 3600 +
                    (igcP.igcLogEntrys.last().snapTime).minute() * 60 +
                    (igcP.igcLogEntrys.last().snapTime).second();


            t = t.addSecs(startTimeSecOfDay);

            flightsummary.setStartTime(t.toString("hh:mm:ss"));
            t.setHMS(0,0,0);
            t = t.addSecs(endTimeSecOfDay);

            flightsummary.setLandingTime(t.toString("hh:mm:ss"));
            flightsummary.setStartAltitude(igcP.igcLogEntrys.first().altitude);

            double flightDistanceKm = (igcP.igcLogEntrys.first().coordonates).distanceSphere(igcP.igcLogEntrys.last().coordonates).toKiloMeters();

            flightsummary.setDistance(flightDistanceKm * 1000);
            int maxAltitude = 0;
            int maxClimb = 0;
            int maxSink = 0;

            for(int i=0; i<igcP.igcLogEntrys.size(); i++) {
                if (igcP.igcLogEntrys[i].altitude > maxAltitude) {
                    maxAltitude = igcP.igcLogEntrys[i].altitude;
                }

                if (i>10 && i < igcP.igcLogEntrys.size() - 10 ) { //filter out start and landing

                    int varioms = igcP.igcLogEntrys[i-1].altitude - igcP.igcLogEntrys[i].altitude; //Not yet valid

                    if (varioms > maxClimb) {
                        maxClimb = varioms;
                    }

                    if (varioms < maxSink) {
                        maxSink = varioms;
                    }
                }

            }

            flightsummary.setMaxAltitude((QString::number(maxAltitude)).toInt());
            flightsummary.setMaxAltitudeGain((QString::number(maxAltitude - igcP.igcLogEntrys.first().altitude)).toInt());

            FlightSummaryLog flightsummarylog;
            flightsummarylog.writeSummaryLogFile(&flightsummary);

        }
       return true;
}



