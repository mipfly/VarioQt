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

#include "TaskInfo.h"

#include <QStringList>

#include "NavigationWaypoint/TaskManager.h"
#include "NavigationWaypoint/ContinuousOptimiser.h"
#include "NavigationUtils/Coord.h"
#include "UnitsUtils/UnitManager.h"

QString TaskInfo::text()
{
    Task &task = TaskManager::instance().task;
    QList<TurnPoint> turnPoints = task.getTurnPoints();

    if (turnPoints.isEmpty())
        return tr("No task loaded");

    // Both distances are measured with the method chosen in Task options, the
    // same one the navigation uses — so what is shown is what the instrument
    // will fly. Say which, since the two differ by ~0.5 %.
    const QString model = Coord::globalDistanceMethod() == CoordDistanceMethod::WGS84
                              ? tr("WGS84 ellipsoid")
                              : tr("FAI sphere");

    // Distances are quoted from the start, as in competition scoring: the
    // leg from take-off to the start cylinder is not part of the task.
    const int first = qBound(0, task.getSSSIndex(), turnPoints.count() - 1);

    float centersKm = 0;
    for (int i = first; i + 1 < turnPoints.count(); i++) {
        centersKm += turnPoints.at(i).getWaypoint().coordonate()
                         .distanceAuto(turnPoints.at(i + 1).getWaypoint().coordonate())
                         .toKiloMeters();
    }

    // A private optimiser, so the answer is the plain shortest route and not
    // the live one, which may have turnpoints frozen behind the pilot or a
    // wind-weighted solution loaded.
    float shortestKm = 0;
    if (turnPoints.count() >= 2) {
        ContinuousOptimiser optimiser;
        optimiser.setTurnPoints(&turnPoints, first);
        optimiser.compute();
        shortestKm = optimiser.getTaskLengthKm();
    }

    QString type;
    switch (task.getTaskType()) {
    case Task::Race:        type = tr("Race to goal"); break;
    case Task::TimeGates:   type = tr("Time gates");   break;
    case Task::ElapsedTime: type = tr("Elapsed time"); break;
    }

    QString start;
    if (task.getTaskType() == Task::TimeGates && !task.timeGates.isEmpty()) {
        QStringList gates;
        for (const QTime &gate : task.timeGates)
            gates.append(formatTime(gate));
        start = gates.join(" ");
    } else {
        start = formatTime(task.getSSSTime());
    }

    QStringList lines;
    lines << tr("Shortest: %1").arg(formatDistance(shortestKm))
          << tr("Centers: %1").arg(formatDistance(centersKm))
          << tr("Model: %1").arg(model)
          << type
          << tr("Start %1  Deadline %2").arg(start, formatTime(task.getTaskDeadline()))
          << tr("Turnpoints: %1").arg(turnPoints.count());
    return lines.join("\n");
}

QString TaskInfo::formatDistance(float km)
{
    SystemDistance distance(km * 1000.0f);
    return QString::number(distance.getValuePrefferedFormat(), 'f', 1)
           + " " + SystemDistance::prefferedUnit();
}

QString TaskInfo::formatTime(const QTime &time)
{
    return time.isValid() ? time.toString("hh:mm") : QString("--:--");
}
