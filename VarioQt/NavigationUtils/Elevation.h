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

#ifndef ELEVATION_H
#define ELEVATION_H

#include <QString>
#include <QtConcurrent/QtConcurrent>

#include "Coord.h"
#include "UnitsUtils/Height.h"

class Elevation
{
public:
    Elevation();
    int getElevation(const Coord &coord);

private:
    quint8 mBuf[9][2884802];
    QString mBufFile[9];
    int mLastUsed = -1;
    QFuture<void> mFuture;

#ifdef __ARMEL__
    const QString mLrZipPath = "/mnt/mipfly/hgt/";
#else
    const QString mLrZipPath = "~/Downloads/hgt/";
#endif

    QString getStdBaseFilename(const Coord &coord);
    bool loadFile(QString fileName,int bufNumber);
    bool prepareFile(QString fileName);
    int getElevationFromBuf(const Coord &coord, int bufNumber);
};

#endif // ELEVATION_H
