#include "FlightModelBindings.h"
#include "Avionics/FlightDataRouter.h"
#include "Avionics/AircraftManager.h"
#include "Avionics/TermalingDetectorManager.h"
#include "NavigationWaypoint/TaskManager.h"
#include "LK8000OLC/OlcManager.h"
#include <QObject>
#include <QDebug>

namespace FlightModelBindings {

void installAircraftBindings()
{
    QObject::connect(&FlightDataRouter::instance(),
            &FlightDataRouter::varioDinamicPressureChanged,
            &AircraftManager::instance().aircraft.airSpeed,
            &AirSpeed::dinamicPressureReceived, Qt::DirectConnection);

    QObject::connect(&FlightDataRouter::instance(),
            &FlightDataRouter::fixSpeedReceived,
            &AircraftManager::instance().aircraft,
            &Aircraft::setSpeed, Qt::DirectConnection);

    QObject::connect(&FlightDataRouter::instance(),
            &FlightDataRouter::varioVerticalSpeedChanged,
            &AircraftManager::instance().aircraft,
            &Aircraft::setVerticalSpeed, Qt::DirectConnection);

    QObject::connect(&FlightDataRouter::instance(),
            &FlightDataRouter::fixSpeedCourseReceived,
            &AircraftManager::instance().aircraft,
            &Aircraft::setSpeedCourse, Qt::DirectConnection);

    QObject::connect(&FlightDataRouter::instance(),
            &FlightDataRouter::fixCourseReceived,
            &AircraftManager::instance().aircraft,
            &Aircraft::setCourse, Qt::DirectConnection);

    QObject::connect(&FlightDataRouter::instance(),
            &FlightDataRouter::fixHeightReceived,
            &AircraftManager::instance().aircraft,
            &Aircraft::setGpsHeight, Qt::DirectConnection);

    QObject::connect(&FlightDataRouter::instance(),
            &FlightDataRouter::varioMslHeightChanged,
            &AircraftManager::instance().aircraft,
            &Aircraft::setMslHeight, Qt::DirectConnection);

    QObject::connect(&FlightDataRouter::instance(),
            &FlightDataRouter::fixCoordonateReceived,
            &AircraftManager::instance().aircraft,
            &Aircraft::setCoord, Qt::DirectConnection);

}

void installNavigationBindings()
{
    //connect aircraft signals to termaling engine=====================================================
    QObject::connect(&AircraftManager::instance().aircraft,
            &Aircraft::courseChanged,
            &TermalingDetectorManager::instance(),
            &TermalingDetectorManager::doHeadingPush
            );

    //connect task and OLC signals ================================================================

    QObject::connect(&FlightDataRouter::instance(),
            &FlightDataRouter::fixCoordonateReceived,
            &TaskManager::instance().task,
            &Task::setCenter, Qt::DirectConnection);

    QObject::connect(&FlightDataRouter::instance(),
            &FlightDataRouter::fixCourseReceived,
            &TaskManager::instance().task,
            &Task::setCourse, Qt::DirectConnection);

    QObject::connect(&AircraftManager::instance().takeoffDetect,
            &TakeoffDetect::takeoff,
            &TaskManager::instance().task,
            &Task::doTakeoff);

    QObject::connect(&AircraftManager::instance().takeoffDetect,
            &TakeoffDetect::landed,
            &TaskManager::instance().task,
            &Task::doLand);

    QObject::connect(&FlightDataRouter::instance(),
            &FlightDataRouter::fixCoordonateReceived,
            &TaskManager::instance().faiAssistCompute,
            &FaiAssistCompute::doPushTaskPoint, Qt::DirectConnection);


}

FlightDataRouter &installSourceProcessingBindings()
{
    QObject::connect(&FlightDataRouter::instance(), &FlightDataRouter::sourceFieldUnavailable,
            &AircraftManager::instance().aircraft, &Aircraft::invalidateSourceField, Qt::DirectConnection);
    auto &sourceRouter = FlightDataRouter::instance();
    AircraftManager::instance().aircraft.bindPrimaryCompatibility(sourceRouter);
    if (!AircraftManager::instance().bindFlightProcessing(sourceRouter))
        qWarning() << "Shared wind/history binding unavailable";
    if (!AircraftManager::instance().bindTemporalProcessing(sourceRouter))
        qWarning() << "Shared temporal calculation binding unavailable";
    if (!TaskManager::instance().task.bindFlightProcessing(sourceRouter))
        qWarning() << "Shared Task geometry binding unavailable";
    if (!OlcManager::instance().olc.bindFlightProcessing(sourceRouter))
        qWarning() << "Shared OLC binding unavailable";
    return sourceRouter;
}

}
