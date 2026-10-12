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

#include "WaypointManager.h"
#include "WptFileHandler.h"
#include "WaypointFilePolicy.h"
#include "Ui/Warning.h"
#include <QDebug>
#include <QFile>

#ifdef __ARMEL__
    const QString WaypointManager::waypointPath = "/mnt/mipfly/waypointFiles/";
#else
    const QString WaypointManager::waypointPath = "waypointFiles/";
#endif

WaypointManager::WaypointManager(QObject *parent) : QObject(parent)
{
    loadDefaultWPs();
}

WaypointManager::~WaypointManager()
{
    saveDefaultWPs();
}

bool WaypointManager::clearDefaultWPs()
{
    if (WaypointFilePolicy::isProtectedTarget(waypointPath, defaultWptFileName)) return false;
    WptFileHandler wptFileHandler(WaypointFilePolicy::targetPath(waypointPath, defaultWptFileName));

    wptFileHandler.waypoints.clear();
    waypoints.clear();
    return wptFileHandler.writeFormatGeo();
}

bool nameLessThan( Waypoint p1, Waypoint p2 )
{
       return p1.name() < p2.name();
    return false;
}

bool distLessThan( Waypoint p1, Waypoint p2 )
{
       return p1.sortDistance() < p2.sortDistance();
    return false;
}

void WaypointManager::sortAlphabetically()
{
    waypointsSorted.clear();
    //waypointsSorted = waypoints; Make sure there is a deep copy performed
    foreach (Waypoint wp, waypoints) {
        waypointsSorted.append(wp);
    }

    qSort(waypointsSorted.begin(),waypointsSorted.end(),nameLessThan);
}

void WaypointManager::sortByDistance(Coord center)
{
    waypointsSorted.clear();
    //waypointsSorted = waypoints; Make sure there is a deep copy performed
    foreach (Waypoint wp, waypoints) {
        waypointsSorted.append(wp);
        waypointsSorted.last().computeSortDistance(center);
    }

    qSort(waypointsSorted.begin(),waypointsSorted.end(),distLessThan);
}

WptLoadResult WaypointManager::loadWPsFromFile(QString filename)
{
    if (WaypointFilePolicy::isProtectedTarget(waypointPath, filename)) return eWPTLOAD_FAIL;
    WptFileHandler fileParser(WaypointFilePolicy::targetPath(waypointPath, filename));

    FileFormats fileFormat = fileParser.getType();

    qDebug() << "Waypoint file format :" << fileFormat << " : " << WaypointFilePolicy::targetPath(waypointPath, filename);

    switch (fileFormat) {
        case eFORMATUNKOWN:
            return eWPTLOAD_FORMATUNKOWN;
            break;
        case eFORMATGEO:
            if (fileParser.readFormatGeo()) waypoints = fileParser.waypoints;
            break;
        case eFORMATOZI:
            if (fileParser.readOzi()) waypoints = fileParser.waypoints;
            break;
        case eFORMATGPX:
            if (fileParser.readGpx()) waypoints = fileParser.waypoints;
            break;
        case eFORMATCOMPEGPS:
            if (fileParser.readCompeGps()) waypoints = fileParser.waypoints;
            break;
        case eFORMATCUP:
            if (fileParser.readCup()) waypoints = fileParser.waypoints;
            break;
    }


    return fileParser.parserResult;
}

bool WaypointManager::saveWPsToFile(QString filename)
{
    if (WaypointFilePolicy::isProtectedTarget(waypointPath, filename)) return false;
    WptFileHandler wptFileHandler(WaypointFilePolicy::targetPath(waypointPath, filename));

    wptFileHandler.waypoints = waypoints;
    return wptFileHandler.writeFormatGeo();
}

bool WaypointManager::waypointFileExists(QString filename)
{
    QFile file(WaypointFilePolicy::targetPath(waypointPath, filename));
    return file.exists();
}

bool WaypointManager::remove(QString filename)
{
    if (WaypointFilePolicy::isProtectedTarget(waypointPath, filename)) return false;
    QFile file(WaypointFilePolicy::targetPath(waypointPath, filename));
    return file.remove();
}

QString WaypointManager::getWaypoitPath()
{
    return waypointPath;
}

void WaypointManager::loadDefaultWPs()
{
    qDebug() << "loadDefaultWPs()";
    loadWPsFromFile(defaultWptFileName);
}

void WaypointManager::saveDefaultWPs()
{
    saveWPsToFile(defaultWptFileName);
}
