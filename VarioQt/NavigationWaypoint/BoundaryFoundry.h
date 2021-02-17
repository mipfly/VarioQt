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

#ifndef BOUNDARYFOUNDRY_H
#define BOUNDARYFOUNDRY_H

#include "Turnpoint.h"
#include "TurnpointBoundary.h"
#include <QList>

class TurnPoint;

class BoundaryFoundry
{
public:
    BoundaryFoundry(TurnPoint tp);

    void setAngleStep(int value);

    void setLineStep(int value);

    QList<TurnPointBoundary> getBoundaryPoints() const;

    void compute();

private:
    TurnPoint turnPoint;

    int angleStep = 1;
    int lineStep = 100;

    QList<TurnPointBoundary> boundaryPoints;
};

#endif // BOUNDARYFOUNDRY_H
