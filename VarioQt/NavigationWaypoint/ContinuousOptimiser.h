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

#ifndef CONTINUOUSOPTIMISER_H
#define CONTINUOUSOPTIMISER_H

#include "Turnpoint.h"
#include "NavigationUtils/Coord.h"
#include <QList>
#include <QVector>
#include <cmath>

// Replaces the discrete BoundaryFoundry + dynamic-programming approach.
//
// Each circular turnpoint is parametrised by a single bearing angle θ ∈ [0, 2π);
// line goals by a signed offset t ∈ [−half_width, +half_width].  The optimum is
// found by coordinate-descent (Gauss–Seidel) sweeps: one TP is updated per step
// while all others are held fixed, using a gradient-descent 1-D line search.
//
// Analytical gradient for circles (no-wind case):
//   ∂f/∂θ  =  −r · [ sin(X.bearingTo(prev) − θ) + sin(X.bearingTo(next) − θ) ]
//
// For wind or line goals a central-difference numerical gradient is used instead.
// An 8-point coarse grid is evaluated before gradient descent to avoid the
// unstable equilibrium at θ+π (the "far side" saddle point).
class ContinuousOptimiser
{
public:
    void setTurnPoints(QList<TurnPoint> *pts, int sssId);

    // Optimise without wind (minimises total ground distance).
    void compute(int numSweeps = 8);

    // Optimise with wind (minimises wind-adjusted air distance).
    void computeWithWind(int windSpeedKph, int windDirDeg, int tasKph, int numSweeps = 8);

    int   count()              const;
    Coord getOptimalPoint(int i)     const;
    float getOptimalParam(int i)     const;

    // When enabled the pilot is assumed to start from anywhere inside the SSS
    // cylinder.  The SSS exit point is then chosen to maximise wind advantage
    // on the first leg: the incoming path to SSS is ignored and the optimiser
    // uses the SSS centre as the notional "previous" point.
    void  setOptimisedStart(bool on) { m_optimisedStart = on; }
    bool  optimisedStart()     const { return m_optimisedStart; }

    // Freeze all TPs before firstActiveTp so they are not re-optimised on
    // subsequent compute() calls.  Use this to lock already-passed TPs once
    // the pilot has exited them (e.g. after exiting SSS, set firstActiveTp
    // to sssId+1 so the SSS exit point stays stable when wind changes).
    void  setFirstActiveTp(int i) { m_firstActiveTp = i; }
    int   firstActiveTp()   const { return m_firstActiveTp; }

    // Update the line-perpendicular bearing for a single TP without resetting
    // the other optimised parameters.  Used by TestTask::rebuild() to refine
    // the goal-line orientation from the actual optimised prev-TP exit point.
    void  updateLinePerpendicular(int i, double perp) {
        if (i >= 0 && i < states.count()) states[i].linePerpendicular = perp;
    }

    // Sum of optimal leg distances from SSSId to the last TP.
    float getTaskLengthKm()          const;

    // Re-solve the current-target TP given the pilot's live location, without
    // modifying the precomputed state.  Returns total remaining ground distance.
    float queryFromLocation(Coord location, int targetId,
                            Coord &target, float &distToTarget) const;

private:
    struct TpState {
        Coord  center;
        float  radiusM           = 400.f;
        TurnPoint::GoalType type = TurnPoint::CylinterEnter;
        double linePerpendicular = 0.0;
        float  param             = 0.f;  // θ (rad) for circle, offset (m) for line
        Coord  point;
    };

    QList<TpState>   states;
    QVector<float>   remainingCosts; // remainingCosts[i] = ground km from TP i to last TP
    int sssId = 0;

    void  initStates();
    void  buildRemainingCosts();
    void  runSweeps(int numSweeps, int ws, int wd, int tas);
    void  updateOne(int i, Coord prev, Coord next, int ws, int wd, int tas);
    void  evalPoint(int i);

    void  updateGoal(int ws, int wd, int tas);
    Coord pointAt(int i, float param) const;
    float legCost(Coord a, Coord b, int ws, int wd, int tas) const;
    float totalCostAt(int i, float param, Coord prev, Coord next,
                      int ws, int wd, int tas) const;

    // 1-D optimisation on the parametrisation of TP i; does not modify state.
    float refineParam(int i, float initParam, Coord prev, Coord next,
                      int ws, int wd, int tas) const;

    bool m_optimisedStart = false;
    int  m_firstActiveTp  = 0;
};

#endif // CONTINUOUSOPTIMISER_H
