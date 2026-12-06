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

#include "TaskOptimiser.h"
#include <QDebug>
#include <QDateTime>
#include <QDataStream>
#include <cmath>
#include "NavigationUtils/E6b.h"

namespace {
bool validCoordinate(const Coord &c)
{
    return c.isValid() && std::isfinite(c.getLat().toDouble())
        && std::isfinite(c.getLon().toDouble())
        && std::abs(c.getLat().toDouble()) <= 90 && std::abs(c.getLon().toDouble()) <= 180;
}
bool sameLocation(const Coord &a, const Coord &b)
{
    return a.isValid() == b.isValid() && a.getLat().toDouble() == b.getLat().toDouble()
        && a.getLon().toDouble() == b.getLon().toDouble();
}
}
TaskOptimiser::TaskOptimiser() {}

void TaskOptimiser::invalidateCache()
{
    ++mRevision;
    mCacheAvailable = false;
    cachedTargetCoord = Coord();
    cachedDistanceGoal = cachedDistanceTarget = 0;
}

// Compare the actual pointed-to definitions as well as explicit setters. Task's
// moveTpUp/Down can mutate this list in place without calling computeTree().
QByteArray TaskOptimiser::routeDefinition(bool &valid) const
{
    QByteArray bytes;
    QDataStream out(&bytes, QIODevice::WriteOnly);
    out.setVersion(QDataStream::Qt_5_0);
    out.setByteOrder(QDataStream::BigEndian);
    out.setFloatingPointPrecision(QDataStream::DoublePrecision);
    out << qint32(SSSId) << qint32(ESSId) << bool(optimumStart)
        << qint32(Coord::globalDistanceMethod()) << qint32(pTurnPoints ? pTurnPoints->size() : 0);
    valid = pTurnPoints && !pTurnPoints->isEmpty();
    if (pTurnPoints) for (const auto &tp : *pTurnPoints) {
        const auto c = tp.getWaypoint().coordonate();
        const double radius = tp.getRadiusLengthMeters(), perpendicular = tp.getGoalLinePerpendicular();
        valid = valid && validCoordinate(c) && std::isfinite(radius) && radius >= 0
            && std::isfinite(perpendicular) && tp.getGoal() >= TurnPoint::Line
            && tp.getGoal() <= TurnPoint::CylinderExit;
        out << c.isValid() << c.getLat().toDouble() << c.getLon().toDouble()
            << qint32(tp.getGoal()) << radius << perpendicular;
    }
    return bytes;
}
void TaskOptimiser::setPTurnPoints(QList<TurnPoint> *value)
{
    pTurnPoints = value;
    mRouteReady = false;
    invalidateCache();
}
void TaskOptimiser::ensureRoute()
{
    bool valid = false;
    const auto definition = routeDefinition(valid);
    if (!mRouteReady || definition != mRouteDefinition) computeTree();
}
void TaskOptimiser::computeTree()
{
    invalidateCache();
    bool valid = false;
    mRouteDefinition = routeDefinition(valid);
    mRouteReady = true;
    continuousOpt.setTurnPoints(valid ? pTurnPoints : nullptr, SSSId);
    continuousOpt.compute();
    optimisedTaskLength = valid ? continuousOpt.getTaskLengthKm() : -1;
}

// Returns total remaining distance from location through the optimised route.
// When optimumStart is set and targetId == SSSId the distance from the pilot to
// the SSS entry is deliberately excluded so the cheapest start point is chosen
// independent of current position.
float TaskOptimiser::optimiseRoute(Coord location, int targetId,
                                   Coord &target, float &distanceTarget)
{
    target = Coord(); distanceTarget = 0;
    ensureRoute();
    if (!validCoordinate(location) || targetId < 0 || targetId >= continuousOpt.count()) return 0;

    float goal = 0;
    if (targetId == SSSId && optimumStart) {
        target = continuousOpt.getOptimalPoint(SSSId);
        distanceTarget = location.distanceAuto(target).toKiloMeters();
        goal = optimisedTaskLength;
    } else {
        goal = continuousOpt.queryFromLocation(location, targetId, target, distanceTarget);
    }
    if (!validCoordinate(target) || !std::isfinite(goal) || goal < 0
        || !std::isfinite(distanceTarget) || distanceTarget < 0) {
        target = Coord(); distanceTarget = 0; return 0;
    }
    return goal;
}

void TaskOptimiser::setSSSId(int value)
{
    if (SSSId != value) { SSSId = value; mRouteReady = false; invalidateCache(); }
}

void TaskOptimiser::setESSId(int value)
{
    if (ESSId != value) { ESSId = value; mRouteReady = false; invalidateCache(); }
}

float TaskOptimiser::getOptimisedTaskLength() const
{
    return optimisedTaskLength;
}

Coord TaskOptimiser::getTargetCoord(Coord location, int targetId)
{
    cacheValues(location, targetId);
    return cachedTargetCoord;
}

Coord TaskOptimiser::getOptimisedLocation(int id) const
{
    return continuousOpt.getOptimalPoint(id);
}

float TaskOptimiser::getDistanceGoal(Coord location, int targetId)
{
    cacheValues(location, targetId);
    return cachedDistanceGoal;
}

float TaskOptimiser::getDistanceTarget(Coord location, int targetId)
{
    cacheValues(location, targetId);
    return cachedDistanceTarget;
}

// Returns the wind-adjusted total air distance (km) from location to targetId,
// summing all remaining legs through the precomputed optimal route.
bool TaskOptimiser::tryGetHeightCost(Coord location, int currentId,
                                     int windSpeed, int windDirDegrees, int trimSpeed,
                                     int targetId, float &outCostKm)
{
    if (pTurnPoints == nullptr || !location.isValid() || trimSpeed <= 0) return false;
    if (currentId < 0 || currentId >= continuousOpt.count()) return false;
    if (targetId < currentId || targetId >= continuousOpt.count()) return false;

    Coord targetLocation = continuousOpt.getOptimalPoint(currentId);
    if (!targetLocation.isValid()) return false;

    double course        = location.bearingTo(targetLocation);
    E6B e6b((int)(course * 57.2957795), trimSpeed, windDirDegrees, windSpeed);
    int groundSpeed = e6b.getGroundSpeed();

    if (groundSpeed == E6B::invalid || groundSpeed <= 0) return false;

    float targetDistance = location.distanceAuto(targetLocation).toKiloMeters();
    if (!std::isfinite(targetDistance) || targetDistance < 0.f) return false;

    float delta          = (float)trimSpeed / (float)groundSpeed;
    float legCost        = delta * targetDistance;
    if (!std::isfinite(legCost)) return false;

    if (currentId >= targetId) {
        outCostKm = legCost;
        return true;
    }

    float restCost = 0.f;
    if (!tryGetHeightCost(targetLocation, currentId + 1,
                          windSpeed, windDirDegrees, trimSpeed, targetId, restCost)) {
        return false;
    }
    float total = legCost + restCost;
    if (!std::isfinite(total)) return false;
    outCostKm = total;
    return true;
}

float TaskOptimiser::getHeightCost(Coord location, int currentId,
                                   int windSpeed, int windDirDegrees, int trimSpeed,
                                   int targetId)
{
    if (pTurnPoints == nullptr) return 0.f;
    if (currentId >= continuousOpt.count()) return 0.f;

    float cost = 0.f;
    if (!tryGetHeightCost(location, currentId, windSpeed, windDirDegrees, trimSpeed, targetId, cost))
        return 100000.f;
    return cost;
}

// Wind-adjusted air distance for a single direct leg from location to target.
bool TaskOptimiser::tryGetHeightCost(Coord location, Coord target,
                                     int windSpeed, int windDirDegrees, int trimSpeed,
                                     float &outCostKm)
{
    if (!location.isValid() || !target.isValid() || trimSpeed <= 0) return false;

    float targetDistance = location.distanceAuto(target).toKiloMeters();
    if (!std::isfinite(targetDistance) || targetDistance < 0.f) return false;

    double course        = location.bearingTo(target);
    E6B e6b((int)(course * 57.2957795), trimSpeed, windDirDegrees, windSpeed);
    int groundSpeed = e6b.getGroundSpeed();

    if (groundSpeed == E6B::invalid || groundSpeed <= 0) return false;

    float delta = (float)trimSpeed / (float)groundSpeed;
    float cost  = delta * targetDistance;
    if (!std::isfinite(cost)) return false;
    outCostKm = cost;
    return true;
}

float TaskOptimiser::getHeightCost(Coord location, Coord target,
                                   int windSpeed, int windDirDegrees, int trimSpeed)
{
    float cost = 0.f;
    if (!tryGetHeightCost(location, target, windSpeed, windDirDegrees, trimSpeed, cost))
        return 100000.f;
    return cost;
}

bool TaskOptimiser::getOptimumStart() const
{
    return optimumStart;
}

void TaskOptimiser::setOptimumStart(bool value)
{
    if (optimumStart != value) { optimumStart = value; mRouteReady = false; invalidateCache(); }
}

void TaskOptimiser::cacheValues(Coord location, int targetId)
{
    ensureRoute();
    qint64 milliseconds = QDateTime::currentMSecsSinceEpoch();
#ifdef TASKOPTIMISER_TESTING
    if (mTestTime >= 0) milliseconds = mTestTime;
#endif
    const qint64 bucket = milliseconds / 100;
    if (mCacheAvailable && cacheTimestamp == bucket && mCachedRevision == mRevision
        && mCachedTarget == targetId && sameLocation(mCachedLocation, location)) return;
    mCacheAvailable = false;
    cachedTargetCoord = Coord(); cachedDistanceGoal = cachedDistanceTarget = 0;
    const float goal = optimiseRoute(location, targetId, cachedTargetCoord, cachedDistanceTarget);
    if (!validCoordinate(cachedTargetCoord) || !std::isfinite(goal) || goal < 0
        || !std::isfinite(cachedDistanceTarget) || cachedDistanceTarget < 0) {
        cachedTargetCoord = Coord(); cachedDistanceGoal = cachedDistanceTarget = 0;
        return;
    }
    cachedDistanceGoal = goal;
    mCachedLocation = location; mCachedTarget = targetId;
    cacheTimestamp = bucket; mCachedRevision = mRevision;
    mCacheAvailable = true;
}

void TaskOptimiser::resetSourceState()
{
    invalidateCache(); cacheTimestamp = 0;
    continuousOpt.setFirstActiveTp(0);
    // Precomputed route belongs to the preserved task definition, not ownship.
}
