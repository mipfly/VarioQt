#include "NaviBindings.h"
#include "Avionics/AircraftManager.h"
#include "Avionics/WindManager.h"
#include "Avionics/FlightDataRouter.h"
#include "NavigationWaypoint/TaskManager.h"
#include <memory>
#include "UnitsUtils/UnitManager.h"
#include <QDataStream>
#include <QCryptographicHash>
#include <cmath>

namespace NaviRuntime {
namespace {
bool qualified(const Coord &c)
{
    return c.isValid() && std::isfinite(c.getLat().toDouble()) && std::isfinite(c.getLon().toDouble())
        && std::abs(c.getLat().toDouble()) <= 90 && std::abs(c.getLon().toDouble()) <= 180;
}
bool samePosition(const Coord &a, const Coord &b)
{
    return qualified(a) && qualified(b) && a.getLat().toDouble() == b.getLat().toDouble()
        && a.getLon().toDouble() == b.getLon().toDouble();
}
void definition(QDataStream &out, const TurnPoint &point)
{
    const auto wp = point.getWaypoint(); const auto c = wp.coordonate();
    out << c.isValid() << c.getLat().toDouble() << c.getLon().toDouble() << wp.name()
        << double(wp.height()) << qint32(point.getGoal()) << double(point.getRadiusLengthMeters())
        << point.getGoalLinePerpendicular();
}
QString targetIdentity(Task &task)
{
    QByteArray bytes;
    QDataStream out(&bytes, QIODevice::WriteOnly);
    out.setVersion(QDataStream::Qt_5_0);
    out.setByteOrder(QDataStream::BigEndian);
    out.setFloatingPointPrecision(QDataStream::DoublePrecision);
    const int mode = task.getNavToSpecial() ? (task.getNavToOptimisedFai() ? 2 : 1) : 0;
    out << qint32(1) << qint32(mode); // Versioned semantic encoding; no ownship/aimpoint.
    if (mode) {
        // FAI exposes a selected special target, not a normal route aimpoint.
        // Its raw selected definition is the public replacement identity (I3-A).
        definition(out, task.getSpecialTurnpoint());
    } else {
        const auto points = task.getTurnPoints();
        out << qint32(task.getNavTargetIndex()) << qint32(task.getSSSIndex())
            << qint32(task.getESSIndex()) << task.getOptimumStart() << qint32(task.getTaskType())
            << task.getSSSTime() << task.getTaskDeadline() << task.timeGates << qint32(points.size());
        for (const auto &point : points) definition(out, point);
    }
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}
}

Controller *bind(Navi &navi, const Sources &sources)
{
    if (auto *bound = Controller::existing(navi)) return bound;
    const QPointer<Aircraft> aircraft(sources.aircraft);
    const QPointer<Task> task(sources.task);
    const QPointer<LastLift> lift(sources.lastLift);
    const QPointer<FlightDataRouter> router(sources.router);
    const QPointer<WindManager> wind(sources.wind);
    // Retain only the last known epoch if the router/session is retired.
    const auto generation = std::make_shared<quint64>(0);
    Reader reader;
    reader.speedUnit=[] { return SystemSpeed::prefferedUnit(); };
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
    reader.inputs = [aircraft, task, lift, router, wind] {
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
        if (task && in.waypointAvailable && in.positionAvailable && qualified(in.position)
            && qualified(in.waypoint) && !samePosition(in.position, in.waypoint)
            && (task->getNavToSpecial() || samePosition(in.position, task->getCenter()))) {
            // The public Task query uses its center internally in normal mode.
            // Never silently optimize for a retained center from another fix.
            in.optimized = task->getNextNavTarget();
            in.optimizedAvailable = qualified(in.optimized);
            if (in.optimizedAvailable) in.optimizedTarget = targetIdentity(*task);
        }
        if (wind && wind->available() && in.fix && in.course && in.speedCourse) {
            // Manager supplies one completed vector, with magnitude in SI m/s.
            in.windSpeedMps = wind->windSpeed().value();
            in.windFromDegrees = wind->windDir().toDegrees();
            in.windSpeedAvailable = in.windDirectionAvailable = true;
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
    if (wind) {
        QObject::connect(wind, &WindManager::windDirComputeFinish, controller, refresh);
        QObject::connect(wind, &WindManager::windSpeedComputeFinish, controller, refresh);
        const auto invalidateWind = [controller] { controller->invalidate(Controller::Wind); };
        QObject::connect(wind, &WindManager::windInvalidated, controller, invalidateWind, Qt::DirectConnection);
        QObject::connect(wind, &QObject::destroyed, controller, invalidateWind);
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
                controller->invalidate(Controller::Track | Controller::Wind);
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
                            &manager.lastLift, &FlightDataRouter::instance(), &WindManager::instance()});
}
