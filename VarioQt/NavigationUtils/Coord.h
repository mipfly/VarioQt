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

#ifndef COORDONATES_H
#define COORDONATES_H

class Latitude;
class Longitude;

#include <QString>
#include <QTime>

#include "UnitsUtils/Distance.h"
#include "Geo.h"

enum cardinalDir
{
    North,
    South,
    East,
    Vest
};

enum CoordDistanceMethod
{
    FAICircle,
    WGS84,
    None
};

class Coord
{
private:
    Latitude mLat;
    Longitude mLon;
    QTime mSnaptime;
    int mGpsHeight = 0;
    bool mGpsHeightSet = false;

    bool mLatSet = false,mLonSet = false;
public:
    static CoordDistanceMethod s_distanceMethod;
    static void setGlobalDistanceMethod(CoordDistanceMethod dm);
    static CoordDistanceMethod globalDistanceMethod();

    Coord();
    Coord(const Latitude &lat, const Longitude &lon);
    ~Coord();
    Distance distanceSphere(const Coord &to) const;
    Distance distanceWGS84(const Coord &to) const;
    Distance distanceAuto(const Coord &to) const;

    static int getDegrees(double coordonate);
    static int getMinutes(double coordonate);
    static int getSeconds(double coordonate);
    static double getCoord(int degrees, int minutes, int seconds);

    double distanceMLat(const Coord &to);
    double distanceMLon(const Coord &to);
    double bearingTo(const Coord &to) const;
    void translateTo(double distancem, double bearing);
    void translateToWGS84(double distancem, double bearing);
    void translateToAuto(double distancem, double bearing);

    void setLat(double lat);
    void setLon(double lon);

    Latitude getLat() const;
    Longitude getLon() const;

    QString getLatStr();
    QString getLonStr();

    void revertLat();
    void revertLon();

    bool isValid() const;

    // Legacy value accessors retain backing storage semantics. Presence must be
    // checked separately; a measured zero GPS height is present.
    QTime snaptime() const;
    bool hasSnaptime() const;
    void setSnaptime(QTime snaptime);
    int gpsHeight() const;
    bool hasGpsHeight() const;
    void setGpsHeight(int gpsHeight);
    // Metadata is not part of the legacy lat/lon stream format.
    void clearMetadata();
};
QDataStream &operator<<(QDataStream &out, const Coord &painting);
QDataStream &operator>>(QDataStream &in, Coord &painting);

#endif // COORDONATES_HPP
