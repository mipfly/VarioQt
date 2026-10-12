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
#include "NavigationUtils/E6b.h"

TaskOptimiser::TaskOptimiser()
{
}

void TaskOptimiser::setPTurnPoints(QList<TurnPoint> *value)
{
    pTurnPoints = value;
}

void TaskOptimiser::computeTree()
{
    if (pTurnPoints == nullptr) return;

    continuousOpt.setTurnPoints(pTurnPoints, SSSId);
    continuousOpt.compute();

    optimisedTaskLength = continuousOpt.getTaskLengthKm();
}

// Returns total remaining distance from location through the optimised route.
// When optimumStart is set and targetId == SSSId the distance from the pilot to
// the SSS entry is deliberately excluded so the cheapest start point is chosen
// independent of current position.
float TaskOptimiser::optimiseRoute(Coord location, int targetId,
                                   Coord &target, float &distanceTarget)
{
    if (continuousOpt.count() == 0) { distanceTarget = 0; return 0; }

    if (targetId == SSSId && optimumStart) {
        target        = continuousOpt.getOptimalPoint(SSSId);
        distanceTarget = location.distanceAuto(target).toKiloMeters();
        return optimisedTaskLength;
    }

    return continuousOpt.queryFromLocation(location, targetId, target, distanceTarget);
}

void TaskOptimiser::setSSSId(int value)
{
    SSSId = value;
}

void TaskOptimiser::setESSId(int value)
{
    ESSId = value;
}

float TaskOptimiser::getOptimisedTaskLength() const
{
    return optimisedTaskLength;
}

Coord TaskOptimiser::getTargetCoord(Coord location, int targetId)
{
    qint64 currentTimestamp = QDateTime::currentMSecsSinceEpoch() / 100;
    if (mCacheAvailable && currentTimestamp == cacheTimestamp) return cachedTargetCoord;
    cacheTimestamp = currentTimestamp;
    cacheValues(location, targetId);
    return cachedTargetCoord;
}

Coord TaskOptimiser::getOptimisedLocation(int id) const
{
    return continuousOpt.getOptimalPoint(id);
}

float TaskOptimiser::getDistanceGoal(Coord location, int targetId)
{
    qint64 currentTimestamp = QDateTime::currentMSecsSinceEpoch() / 100;
    if (mCacheAvailable && currentTimestamp == cacheTimestamp) return cachedDistanceGoal;
    cacheTimestamp = currentTimestamp;
    cacheValues(location, targetId);
    return cachedDistanceGoal;
}

float TaskOptimiser::getDistanceTarget(Coord location, int targetId)
{
    qint64 currentTimestamp = QDateTime::currentMSecsSinceEpoch() / 100;
    if (mCacheAvailable && currentTimestamp == cacheTimestamp) return cachedDistanceTarget;
    cacheTimestamp = currentTimestamp;
    cacheValues(location, targetId);
    return cachedDistanceTarget;
}

// Returns the wind-adjusted total air distance (km) from location to targetId,
// summing all remaining legs through the precomputed optimal route.
float TaskOptimiser::getHeightCost(Coord location, int currentId,
                                   int windSpeed, int windDirDegrees, int trimSpeed,
                                   int targetId)
{
    if (pTurnPoints == nullptr) return 0.f;
    if (currentId >= continuousOpt.count()) return 0.f;

    Coord targetLocation = continuousOpt.getOptimalPoint(currentId);
    double course        = location.bearingTo(targetLocation);
    E6B e6b((int)(course * 57.2957795), trimSpeed, windDirDegrees, windSpeed);
    int groundSpeed = e6b.getGroundSpeed();

    if (groundSpeed == E6B::invalid || groundSpeed == 0) return 100000.f;

    float targetDistance = location.distanceAuto(targetLocation).toKiloMeters();
    float delta          = (float)trimSpeed / (float)groundSpeed;

    if (currentId >= targetId) {
        return delta * targetDistance;
    }
    return delta * targetDistance
         + getHeightCost(targetLocation, currentId + 1,
                         windSpeed, windDirDegrees, trimSpeed, targetId);
}

// Wind-adjusted air distance for a single direct leg from location to target.
float TaskOptimiser::getHeightCost(Coord location, Coord target,
                                   int windSpeed, int windDirDegrees, int trimSpeed)
{
    float targetDistance = location.distanceAuto(target).toKiloMeters();
    double course        = location.bearingTo(target);
    E6B e6b((int)(course * 57.2957795), trimSpeed, windDirDegrees, windSpeed);
    int groundSpeed = e6b.getGroundSpeed();

    if (groundSpeed == E6B::invalid || groundSpeed == 0) return 100000.f;

    float delta = (float)trimSpeed / (float)groundSpeed;
    return delta * targetDistance;
}

bool TaskOptimiser::getOptimumStart() const
{
    return optimumStart;
}

void TaskOptimiser::setOptimumStart(bool value)
{
    optimumStart = value;
}

void TaskOptimiser::cacheValues(Coord location, int targetId)
{
    mCacheAvailable = true;
    cachedDistanceGoal = optimiseRoute(location, targetId,
                                       cachedTargetCoord, cachedDistanceTarget);
}

void TaskOptimiser::resetSourceState()
{
    mCacheAvailable = false; cacheTimestamp = 0;
    cachedDistanceGoal = cachedDistanceTarget = 0; cachedTargetCoord = Coord();
    continuousOpt.setFirstActiveTp(0);
    // Precomputed route belongs to the preserved task definition, not ownship.
}
