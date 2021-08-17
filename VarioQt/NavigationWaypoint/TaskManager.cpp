#include "TaskManager.h"
#include "Avionics/AircraftManager.h"

TaskManager::TaskManager(QObject *parent):QObject(parent),
    task(&glider,&faiAssistCompute)
{

}

QString TaskManager::getNearestWpName()
{
    Distance dist(250);
    int wpIndex = -1;
    Coord myPos = AircraftManager::instance().aircraft.coord();
    for(int i=0;i<waypointManager.waypoints.count();i++)
    {
        Distance loopDist = myPos.distanceSphere(waypointManager.waypoints.at(i).coordonate());
        if(loopDist < dist)
        {
            dist = loopDist;
            wpIndex = i;
        }
    }
    if(wpIndex != -1)
    {
        return waypointManager.waypoints.at(wpIndex).name().replace(" ","_");
    }
    return QString("No-Location");
}
