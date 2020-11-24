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

#ifndef GEO_H
#define GEO_H

#include <QString>

class Coordonate
{
protected:
    double m_decDegrees;
    virtual QString hemishpereStr();

public:
    enum CoordinateFormat {DegreesMinutesSeconds, DegreesMinutesSecondsWithHemisphere, DegreesMinutes, DegreesMinutesWithHemisphere};

    Coordonate(double val);

    double deg() const;		// integer degrees only
    double decMin() const;	// decimal minutes

    double toDouble() const;
    Coordonate operator += (const Coordonate toAdd);
    int degrees();
    int minutes();
    int seconds();

    QString toString(CoordinateFormat format);
};

class Latitude : public Coordonate
{
public:
    static double fromNmeaString(QString degreeStr, QString hemisphereStr);

    enum Hemishpere {North, South};

    Latitude();

    Latitude(double val);

    Latitude::Hemishpere card() const;

    QString hemishpereStr() override;
};

class Longitude: public Coordonate
{
public:
    static double fromNmeaString(QString degreeStr, QString hemisphereStr);

    enum Hemisphere {East, West};

    Longitude();

    Longitude(double val);

    Longitude::Hemisphere card() const;

    QString hemishpereStr() override;
};

#endif
