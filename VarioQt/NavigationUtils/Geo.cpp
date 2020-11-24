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

/*
    Reference for coordinate format conversion formulas:
    https://en.wikipedia.org/wiki/Geographic_coordinate_conversion
*/
#include "Geo.h"

#include <cmath>
#include <iostream>

// Degree

QString Coordonate::hemishpereStr()
{
    if(m_decDegrees >=0)return QString("+");
    else return QString("-");
}

Coordonate::Coordonate(double val) {
    m_decDegrees = val;
}

int Coordonate::degrees()
{
    double coordonate = fabs(m_decDegrees);
    double degrees;
    modf(coordonate,&degrees);
    return (int)degrees;
}

int Coordonate::minutes()
{
    double coordonate = fabs(m_decDegrees);
    double degrees;
    modf(coordonate,&degrees);
    double minutes;
    modf((coordonate-degrees)*60, &minutes);
    return (int)minutes;
}

int Coordonate::seconds()
{
    double coordonate = fabs(m_decDegrees);
    double degrees;
    modf(coordonate,&degrees);
    double minutes;
    modf((coordonate-degrees)*60, &minutes);
    float seconds = ((float)coordonate - (float)degrees - ((float)minutes)/60) * 3600;
    return (int)seconds;
}

QString Coordonate::toString(CoordinateFormat format = CoordinateFormat::DegreesMinutesWithHemisphere)
{
    QString valueStr;

    valueStr +=hemishpereStr();

    if(format == CoordinateFormat::DegreesMinutesWithHemisphere)
    {
        valueStr += QString("%1").arg(fabs(m_decDegrees),8,'f',4,'0');
        return valueStr;
    }
    if(format == CoordinateFormat::DegreesMinutesSecondsWithHemisphere)
    {
        valueStr += QString::number(degrees()).rightJustified(3,'0');
        valueStr += "°";
        valueStr += QString::number(minutes()).rightJustified(2,'0');
        valueStr += "'";
        valueStr += QString::number(seconds()).rightJustified(2,'0');
        valueStr += "\"";
        return valueStr;
    }
    return QString();
}

double Coordonate::toDouble() const
{
    return m_decDegrees;
}

Coordonate Coordonate::operator +=(const Coordonate toAdd)
{
    return Latitude(this->toDouble()+toAdd.toDouble());
}

// Latitude

double Latitude::fromNmeaString(QString degreeStr, QString hemisphereStr)
{
    double degrees = degreeStr.mid(0, 2).toDouble();
    double minutes = degreeStr.mid(2).toDouble();
    int sign = (hemisphereStr == "N") ? 1 : -1;
    return (degrees + minutes / 60) * sign;
}

Latitude::Latitude() : Coordonate(0)
{

}

Latitude::Latitude(double val) : Coordonate(val) {}

Latitude::Hemishpere Latitude::card() const {
    return m_decDegrees > 0 ? Latitude::Hemishpere::North : Latitude::Hemishpere::South;
}

QString Latitude::hemishpereStr()
{
    if(m_decDegrees>0)return QString("N");
    else return QString("S");
}

// Longitude

double Longitude::fromNmeaString(QString degreeStr, QString hemisphereStr)
{
    double degrees = degreeStr.mid(0, 3).toDouble();
    double minutes = degreeStr.mid(3).toDouble();
    int sign = (hemisphereStr == "E") ? 1 : -1;
    return (degrees + minutes / 60) * sign;
}

Longitude::Longitude():Coordonate(0)
{

}

Longitude::Longitude(double val) : Coordonate(val) {}

Longitude::Hemisphere Longitude::card() const {
    return m_decDegrees > 0 ? Longitude::Hemisphere::East : Longitude::Hemisphere::West;
}

QString Longitude::hemishpereStr()
{
    if(m_decDegrees>0)return QString("E");
    else return QString("W");
}

