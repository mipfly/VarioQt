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

#ifndef TASKOPTIMISER_H
#define TASKOPTIMISER_H

#include "Turnpoint.h"
#include "ContinuousOptimiser.h"
#include <QList>

class TaskOptimiser
{
public:
    TaskOptimiser();
    void resetSourceState();
#ifdef TASKOPTIMISER_TESTING
    // Fixed millisecond clock for deterministic cache tests; absent in production.
    void setCacheTimeForTest(qint64 milliseconds) { mTestTime = milliseconds; }
#endif
    bool ownshipCacheAvailable() const { return mCacheAvailable; }

    void setPTurnPoints(QList<TurnPoint> *value);

    // Runs the continuous iterative optimisation over the full task.
    void computeTree();

    float optimiseRoute(Coord location, int targetId, Coord &target, float &distanceTarget);

    void setSSSId(int value);
    void setESSId(int value);

    float getOptimisedTaskLength() const;
    Coord getTargetCoord(Coord location, int targetId);
    Coord getOptimisedLocation(int id) const;
    float getDistanceGoal(Coord location, int targetId);
    float getDistanceTarget(Coord location, int targetId);
    bool tryGetHeightCost(Coord location, int currentId, int windSpeed, int windDirDegrees, int trimSpeed, int targetId, float &outCostKm);
    bool tryGetHeightCost(Coord location, Coord target, int windSpeed, int windDirDegrees, int trimSpeed, float &outCostKm);
    float getHeightCost(Coord location, int currentId, int windSpeed, int windDirDegrees, int trimSpeed, int targetId);
    float getHeightCost(Coord location, Coord target, int windSpeed, int windDirDegrees, int trimSpeed);

    bool getOptimumStart() const;
    void setOptimumStart(bool value);

private:
    int SSSId = 0;
    int ESSId = 0;
    QList<TurnPoint> *pTurnPoints = nullptr;

    ContinuousOptimiser continuousOpt;
    float optimisedTaskLength = -1;

    bool mCacheAvailable = false;
    qint64 cacheTimestamp    = 0;
    bool optimumStart        = false;

    quint64 mRevision = 0, mCachedRevision = 0;
    QByteArray mRouteDefinition;
    bool mRouteReady = false;
    Coord mCachedLocation;
    int mCachedTarget = -1;
#ifdef TASKOPTIMISER_TESTING
    qint64 mTestTime = -1;
#endif
    float cachedDistanceGoal = 0;
    float cachedDistanceTarget = 0;
    Coord cachedTargetCoord;

    void cacheValues(Coord location, int targetId);
    void invalidateCache();
    QByteArray routeDefinition(bool &valid) const;
    void ensureRoute();
};

#endif // TASKOPTIMISER_H
