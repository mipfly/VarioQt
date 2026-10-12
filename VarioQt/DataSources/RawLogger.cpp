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

#include "RawLogger.h"
#include <QFile>
#include <QString>

#include "Application/ApplicationManager.h"

RawLogger::RawLogger()
{
    logFile.setFileName("raw.log");
    // Deliberately not opened here: raw logging is off by default and switched
    // on from Avionics -> NMEA log, so an instrument nobody has configured
    // never writes raw.log at all.
}

RawLogger::~RawLogger()
{
    if(logFile.isOpen())
    {
        logFile.close();
    }
}

void RawLogger::open()
{
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
    if(!logFile.isOpen())
    {
        logFile.open(QFile::WriteOnly|QFile::Truncate);
    }
}

void RawLogger::doMessageLog(QString message)
{
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
    if(!ApplicationManager::instance().loggingSettings.rawNmeaLog())
    {
        // Switched off from the menu: stop writing straight away rather than
        // waiting for a restart.
        if(logFile.isOpen())logFile.close();
        return;
    }

    // Switched on: opens truncated, so each logging session starts clean.
    open();
    if(logFile.isOpen())logFile.write(message.toUtf8());
}
