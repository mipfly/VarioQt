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

#ifndef FLIGHTLOG_H
#define FLIGHTLOG_H


#include <QDateTime>

class FlightLog
{

public:
  void  startLogging();
  void  stopLogging();
  void addFlightLogTurnpoint(int tpIndex);

private:
 //   const NmeaParser &gpsParser;
 //   const NmeaParser &varioParser;

    void setTempSummaryLog();
    void updateSummaryLog();
    void writeSummaryLog();

    bool isLogging;

//    VarioCompute *vComp;
    QDateTime qdatetime;
    QDateTime logTime;
//    Coord startCoord;

    void doLog();
    int counter=0;
    int delaycount=0;

protected:


};

#endif // FLIGHTLOG_H

