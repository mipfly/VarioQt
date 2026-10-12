#include "TaskManager.h"
#include "Avionics/AircraftManager.h"

TaskManager::TaskManager(QObject *parent):QObject(parent),
    task(&glider,&faiAssistCompute)
{

}

QString TaskManager::getNearestWpName()
{
    const auto match = findNearestWp(AircraftManager::instance().aircraft.coord());
    if(match.found)
    {
        return QString(match.name).replace(" ","_");
    }
    return QString("No-Location");
}

TakeoffIdentification::LegacyWaypointMatch TaskManager::findNearestWp(const Coord &position) const
{
    Distance dist(250);
    int wpIndex = -1;
    for(int i=0;i<waypointManager.waypoints.count();i++)
    {
        Distance loopDist = position.distanceSphere(waypointManager.waypoints.at(i).coordonate());
        if(loopDist < dist)
        {
            dist = loopDist;
            wpIndex = i;
        }
    }
    TakeoffIdentification::LegacyWaypointMatch match;
    if(wpIndex != -1)
    {
        match.found = true;
        match.name = waypointManager.waypoints.at(wpIndex).name();
        match.index = wpIndex;
        match.distanceMeters = dist.toMeters();
    }
    return match;
}
