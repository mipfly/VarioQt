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

#include "ContinuousOptimiser.h"
#include "NavigationUtils/E6b.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <QVector>

void ContinuousOptimiser::setTurnPoints(QList<TurnPoint> *pts, int sid)
{
    sssId = sid;
    states.clear();
    remainingCosts.clear();
    if (!pts) return;

    for (const TurnPoint &tp : *pts) {
        TpState s;
        s.center            = tp.getWaypoint().coordonate();
        s.radiusM           = tp.getRadiusLengthMeters();
        s.type              = tp.getGoal();
        s.linePerpendicular = tp.getGoalLinePerpendicular();
        s.param             = 0.f;
        s.point             = s.center;
        states.append(s);
    }
    initStates();
}

void ContinuousOptimiser::initStates()
{
    for (TpState &s : states) {
        s.param = 0.f;
        s.point = s.center;
    }
}

void ContinuousOptimiser::compute(int numSweeps)
{
    runSweeps(numSweeps, 0, 0, 0);
    buildRemainingCosts();
}

void ContinuousOptimiser::computeWithWind(int ws, int wd, int tas, int numSweeps)
{
    // Reset active TP params before every wind optimisation so results are
    // independent of the previous state.  Without this, warm-starting from a
    // stale param can converge to a different local optimum depending on the
    // order wind controls were adjusted.  The 8-point coarse grid in
    // refineParam then reliably finds the correct basin from param = 0.
    int startId = std::max(std::max(0, sssId), m_firstActiveTp);
    for (int i = startId; i < states.count(); i++) {
        states[i].param = 0.f;
        states[i].point = states[i].center;
    }
    runSweeps(numSweeps, ws, wd, tas);
    buildRemainingCosts();
}

void ContinuousOptimiser::buildRemainingCosts()
{
    int n = states.count();
    remainingCosts.resize(n);
    if (n == 0) return;
    remainingCosts[n - 1] = 0.f;
    for (int i = n - 2; i >= 0; i--) {
        remainingCosts[i] = states[i].point.distanceAuto(states[i + 1].point).toKiloMeters()
                          + remainingCosts[i + 1];
    }
}

void ContinuousOptimiser::runSweeps(int numSweeps, int ws, int wd, int tas)
{
    int n = states.count();
    if (n < 2) return;
    // Start from sssId, but skip any TPs that have been frozen (already passed).
    int startId = std::max(std::max(0, sssId), m_firstActiveTp);

    for (int sweep = 0; sweep < numSweeps; sweep++) {
        // Forward pass
        for (int i = startId; i < n - 1; i++) {
            // Optimised start: pilot is already inside SSS and can exit from
            // any bearing.  Use the SSS centre as the notional incoming point
            // so the exit angle is driven purely by the first outgoing leg
            // (wind-optimal) rather than by the approach path before SSS.
            Coord prev = (m_optimisedStart && i == sssId)
                         ? states[sssId].center
                         : (i > 0) ? states[i - 1].point : states[0].center;
            updateOne(i, prev, states[i + 1].point, ws, wd, tas);
        }
        updateGoal(ws, wd, tas);
        // Backward pass
        for (int i = n - 2; i >= startId; i--) {
            Coord prev = (m_optimisedStart && i == sssId)
                         ? states[sssId].center
                         : (i > 0) ? states[i - 1].point : states[0].center;
            updateOne(i, prev, states[i + 1].point, ws, wd, tas);
        }
        updateGoal(ws, wd, tas);
    }
}

/* The sweeps stop one short of the goal, which setTurnPoints parks on its
   centre. That is right for a goal line, which is crossed at the centre, but a
   goal cylinder is reached at its rim — without this the last leg, and with it
   the task length and every remaining-distance figure, is one radius too long.
   The rim point nearest the previous optimised point is found the way every
   other turnpoint is, with the centre standing in as the "next" point. */
void ContinuousOptimiser::updateGoal(int ws, int wd, int tas)
{
    int n = states.count();
    if (n < 2) return;
    TpState &goal = states[n - 1];
    if (goal.type == TurnPoint::GoalType::Line || goal.radiusM < 1.0f) return;
    goal.param = refineParam(n - 1, goal.param, states[n - 2].point, goal.center, ws, wd, tas);
    evalPoint(n - 1);
}

void ContinuousOptimiser::evalPoint(int i)
{
    states[i].point = pointAt(i, states[i].param);
}

Coord ContinuousOptimiser::pointAt(int i, float param) const
{
    const TpState &s = states[i];
    if (s.type == TurnPoint::GoalType::Line) {
        float half = s.radiusM / 2.0f;
        float t    = std::max(-half, std::min(half, param));
        Coord p    = s.center;
        if (std::abs(t) > 0.1f) {
            double angle = s.linePerpendicular + (t > 0 ? M_PI_2 : -M_PI_2);
            p.translateToAuto(std::abs(t), angle);
        }
        return p;
    }
    // Circle: normalise θ to [0, 2π)
    float theta = std::fmod(param, 2.0f * (float)M_PI);
    if (theta < 0.f) theta += 2.0f * (float)M_PI;
    Coord p = s.center;
    p.translateToAuto(s.radiusM, theta);
    return p;
}

float ContinuousOptimiser::legCost(Coord a, Coord b, int ws, int wd, int tas) const
{
    float km = a.distanceAuto(b).toKiloMeters();
    if (tas <= 0 || ws <= 0) return km;
    // Inline the E6B wind-triangle formula in floating-point.
    // E6B::getGroundSpeed() returns round(...), which makes the cost function
    // piecewise-constant and the numerical gradient identically zero almost
    // everywhere.  Using the same maths without rounding gives a smooth,
    // differentiable cost that lets gradient descent converge properly.
    //
    //   swc  = (ws/tas) * sin(wd_rad - crs_rad)   [sine wind correction]
    //   gs   = tas * sqrt(1 - swc²) - ws * cos(wd_rad - crs_rad)
    //
    // wd is the FROM direction (same convention as E6B).
    double crsRad = a.bearingTo(b);               // radians, from Coord::bearingTo
    double wdRad  = wd * (M_PI / 180.0);
    double swc    = (double)ws / tas * std::sin(wdRad - crsRad);
    if (std::abs(swc) > 1.0) return km * 1e6f;   // can't make course (wind > TAS crosswind)
    double gs = tas * std::sqrt(1.0 - swc * swc) - ws * std::cos(wdRad - crsRad);
    if (gs <= 0.0) return km * 1e6f;
    return km * (float)tas / (float)gs;
}

float ContinuousOptimiser::totalCostAt(int i, float param, Coord prev, Coord next,
                                        int ws, int wd, int tas) const
{
    Coord X = pointAt(i, param);
    // Optimised start: the pilot is already inside the SSS and chooses when/where
    // to exit — there is no real flight from SSS centre to the exit rim.  Using
    // the full wind cost for that phantom leg would penalise exits on the windward
    // side, incorrectly pushing the exit to the downwind rim.  All exit points
    // lie on the same circle (same radius from centre), so legCost(centre, exit,
    // ws=0) = SSS_radius = constant — the approach term cancels out and the
    // optimiser minimises only the departure leg (exit → next TP), which is what
    // we want.
    float approachCost = (m_optimisedStart && i == sssId)
                         ? legCost(prev, X, 0, 0, 0)
                         : legCost(prev, X, ws, wd, tas);
    // Goal cylinder: the task ends on the rim, nobody flies on to the centre.
    // Same trick — charged without wind that phantom leg is the radius for
    // every rim point, so only the arrival leg decides where the rim is met.
    float departureCost = (i == states.count() - 1)
                          ? legCost(X, next, 0, 0, 0)
                          : legCost(X, next, ws, wd, tas);
    return approachCost + departureCost;
}

float ContinuousOptimiser::refineParam(int i, float initParam,
                                        Coord prev, Coord next,
                                        int ws, int wd, int tas) const
{
    const TpState &s = states[i];
    if (s.radiusM < 1.0f) return initParam;

    bool isLine  = (s.type == TurnPoint::GoalType::Line);
    bool useWind = (ws > 0 && tas > 0);

    float param = initParam;

    if (!isLine) {
        // 8-point coarse grid to avoid the saddle point at θ+π.
        // The analytical gradient has a stable minimum and an unstable
        // equilibrium 180° away; starting from the grid's best candidate
        // ensures convergence to the true minimum.
        float bestCost = FLT_MAX;
        float bestParam = initParam;
        for (int k = 0; k < 8; k++) {
            float p = k * (float)(M_PI / 4.0);
            float c = totalCostAt(i, p, prev, next, ws, wd, tas);
            if (c < bestCost) { bestCost = c; bestParam = p; }
        }
        float initCost = totalCostAt(i, initParam, prev, next, ws, wd, tas);
        param = (bestCost < initCost) ? bestParam : initParam;
    }

    float cost0 = totalCostAt(i, param, prev, next, ws, wd, tas);

    for (int iter = 0; iter < 25; iter++) {
        float grad;
        if (isLine || useWind) {
            // Central-difference numerical gradient
            float eps = isLine ? 1.0f : 1e-4f;
            float cp  = totalCostAt(i, param + eps, prev, next, ws, wd, tas);
            float cm  = totalCostAt(i, param - eps, prev, next, ws, wd, tas);
            // Descent direction is the negated partial derivative
            grad = -(cp - cm) / (2.0f * eps);
        } else {
            // Analytical gradient for circle without wind.
            // Descent direction: sin(X.bearingTo(prev) − θ) + sin(X.bearingTo(next) − θ)
            // (The factor −r absorbed into alpha; only sign matters for backtracking.)
            Coord X   = pointAt(i, param);
            float bP  = (float)X.bearingTo(prev);
            float bN  = (float)X.bearingTo(next);
            grad = std::sin(bP - param) + std::sin(bN - param);
        }

        if (std::abs(grad) < 1e-7f) break;

        // Armijo backtracking: start at alpha=1 (radian / metre) and halve
        float alpha   = 1.0f;
        bool improved = false;
        for (int j = 0; j < 20; j++) {
            float newParam = param + alpha * grad;
            float newCost  = totalCostAt(i, newParam, prev, next, ws, wd, tas);
            if (newCost < cost0 - 1e-9f) {
                param = newParam; cost0 = newCost; improved = true; break;
            }
            alpha *= 0.5f;
        }
        if (!improved) break;
    }
    return param;
}

void ContinuousOptimiser::updateOne(int i, Coord prev, Coord next, int ws, int wd, int tas)
{
    if (i < sssId)          { states[i].point = states[i].center; return; }
    if (i < m_firstActiveTp) { return; }  // TP already passed — keep its position
    states[i].param = refineParam(i, states[i].param, prev, next, ws, wd, tas);
    evalPoint(i);
}

float ContinuousOptimiser::queryFromLocation(Coord location, int targetId,
                                              Coord &target, float &distToTarget) const
{
    if (targetId < 0 || targetId >= states.count()) {
        target = Coord(); distToTarget = 0.f; return 0.f;
    }

    Coord nextOpt = (targetId + 1 < states.count())
                  ? states[targetId + 1].point
                  : states[targetId].center;

    float refined  = refineParam(targetId, states[targetId].param, location, nextOpt, 0, 0, 0);
    target         = pointAt(targetId, refined);
    distToTarget   = location.distanceAuto(target).toKiloMeters();

    float legToNext  = (targetId + 1 < states.count())
                     ? target.distanceAuto(nextOpt).toKiloMeters()
                     : 0.f;
    float downstream = (targetId + 1 < remainingCosts.count())
                     ? remainingCosts[targetId + 1]
                     : 0.f;

    return distToTarget + legToNext + downstream;
}

Coord ContinuousOptimiser::getOptimalPoint(int i) const
{
    if (i < 0 || i >= states.count()) return Coord();
    return states[i].point;
}

float ContinuousOptimiser::getOptimalParam(int i) const
{
    if (i < 0 || i >= states.count()) return 0.f;
    return states[i].param;
}

int ContinuousOptimiser::count() const
{
    return states.count();
}

float ContinuousOptimiser::getTaskLengthKm() const
{
    if (sssId < 0 || sssId >= remainingCosts.count()) return 0.f;
    return remainingCosts[sssId];
}
