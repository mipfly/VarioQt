#include "NaviBindings.h"
#include "Avionics/AircraftManager.h"
#include "Avionics/FlightDataRouter.h"
#include "NavigationWaypoint/TaskManager.h"
#include <memory>

namespace NaviRuntime {
Controller *bind(Navi &navi, const Sources &sources)
{
    if (auto *bound = Controller::existing(navi)) return bound;
    const QPointer<Aircraft> aircraft(sources.aircraft);
    const QPointer<Task> task(sources.task);
    const QPointer<LastLift> lift(sources.lastLift);
    const QPointer<FlightDataRouter> router(sources.router);
    // Retain only the last known epoch if the router/session is retired.
    const auto generation = std::make_shared<quint64>(0);
    Reader reader;
    reader.context = [aircraft, router, generation] {
        Context c; c.generation = *generation;
        if (!router || !router->onOwnerThread()) return c;
        c.generation = router->transitionToken().generation; *generation = c.generation;
        c.ready = router->publicationOpen() && !router->transitionPending();
        c.publishing = router->publicationActive();
        if (!aircraft) return c;
        c.authority = aircraft->usingTypedCompatibility() ? 2
            : aircraft->legacyFlightOutputsAllowed() ? 1 : 0;
        c.supported = c.authority == 1 && router->liveSideEffectsAllowed();
        return c;
    };
    reader.inputs = [aircraft, task, lift, router] {
        Inputs in;
        if (!aircraft || !router) return in;
        using F = FlightDataRouter::Field;
        in.fix = router->available(F::Fix);
        in.course = aircraft->available(F::Course) && router->available(F::Course);
        in.speedCourse = aircraft->available(F::SpeedCourse) && router->available(F::SpeedCourse)
            && aircraft->available(F::GroundSpeed) && router->available(F::GroundSpeed);
        in.trackDegrees = aircraft->course().toDegrees();
        in.positionAvailable = aircraft->available(F::Coordinate) && router->available(F::Coordinate);
        in.position = aircraft->coord();
        if (task && task->navigationAvailable()) {
            if (task->getNavToSpecial()) {
                // navigationAvailable also guards the existing FAI target mode.
                in.waypoint = task->getSpecialTurnpoint().getWaypoint().coordonate();
                in.waypointAvailable = true;
            } else {
                const auto points = task->getTurnPoints(); const int index = task->getNavTargetIndex();
                if (index >= 0 && index < points.size()) {
                    in.waypoint = points.at(index).getWaypoint().coordonate();
                    in.waypointAvailable = true;
                }
            }
        }
        if (lift) { in.liftAvailable = lift->available(); in.lift = lift->coordonate(); }
        return in;
    };
    auto *controller = Controller::attach(navi, std::move(reader));
    const auto refresh = [controller] { controller->request(); };
    if (aircraft) {
        QObject::connect(aircraft, &Aircraft::courseChanged, controller, refresh);
        QObject::connect(aircraft, &Aircraft::coordChanged, controller, refresh);
        QObject::connect(aircraft, &Aircraft::speedChanged, controller, refresh);
        QObject::connect(aircraft, &Aircraft::speedCourseChanged, controller, refresh);
        QObject::connect(aircraft, &Aircraft::primaryCompatibilityCommitted, controller, refresh);
        QObject::connect(aircraft, &QObject::destroyed, controller, refresh);
    }
    if (task) {
        QObject::connect(task, &Task::tasktp, controller, refresh);
        QObject::connect(task, &QObject::destroyed, controller, refresh);
    }
    if (lift) {
        QObject::connect(lift, &LastLift::liftDir, controller, refresh);
        QObject::connect(lift, &QObject::destroyed, controller, refresh);
    }
    if (router) {
        const auto invalidate = [controller](quint64) { controller->invalidate(); };
        QObject::connect(router, &FlightDataRouter::sourceResetRequired, controller, invalidate, Qt::DirectConnection);
        QObject::connect(router, &FlightDataRouter::sourceStateInvalidated, controller, invalidate, Qt::DirectConnection);
        QObject::connect(router, &FlightDataRouter::sourceFieldUnavailable, controller, [controller](int field) {
            using F = FlightDataRouter::Field;
            const auto f = static_cast<F>(field);
            if (f == F::Fix) controller->invalidate();
            else if (f == F::Course || f == F::GroundSpeed || f == F::SpeedCourse)
                controller->invalidate(Controller::Track);
            else if (f == F::Coordinate) controller->invalidate(Controller::Position);
        }, Qt::DirectConnection);
        QObject::connect(router, &FlightDataRouter::publicationUnwound, controller, refresh);
        QObject::connect(router, &FlightDataRouter::transitionRequestResolved, controller, refresh);
        QObject::connect(router, &FlightDataRouter::resetAcknowledged, controller, refresh);
        QObject::connect(router, &FlightDataRouter::liveRestored, controller, refresh);
        QObject::connect(router, &QObject::destroyed, controller, refresh);
    }
    return controller;
}
}
void Navi::bindRuntime()
{
    if (NaviRuntime::Controller::existing(*this)) return;
    auto &manager = AircraftManager::instance();
    NaviRuntime::bind(*this, {&manager.aircraft, &TaskManager::instance().task,
                            &manager.lastLift, &FlightDataRouter::instance()});
}
