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

#include "UnitConverter.h"

UnitConverter::UnitConverter()
{

}

float UnitConverter::metersPerSecondToFeetsPerMinute(float mPerSec)
{
    return mPerSec * 196.850394;
}

float UnitConverter::metersPerSecondToKilometersPerHour(float mPerSec)
{
    return mPerSec * 3.6;
}

float UnitConverter::feetsPerMinuteToMetersPerSecond(float ftPerMinute)
{
    return ftPerMinute / 196.850394;
}

float UnitConverter::metersToFeets(float m)
{
    return m * 3.2808399;
}

float UnitConverter::feetsToMeters(float ft)
{
    return ft / 3.2808399;
}

float UnitConverter::kilometersPerHourToKnots(float kmPerH)
{
    return kmPerH * 0.539956803;
}

float UnitConverter::KnotsToKmetersPerHour(float knots)
{
    return knots * 1.85200;
}

float UnitConverter::metersToMiles(float m)
{
    return m * 0.000621371192;
}

float UnitConverter::metersToKilometers(float m)
{
    return m/1000;
}

float UnitConverter::kilometersPerHourToMilesPerHour(float kmPerH)
{
    return kmPerH * 0.621371192;
}

float UnitConverter::kilometersPerHourToMetersPerSecond(float kmPerH)
{
    return kmPerH / 3.6;
}

float UnitConverter::milesPerHourToMetersPerSecond(float miPerh)
{
    return miPerh * 0.4470400;
}

float UnitConverter::KnotsToMetersPerSecond(float knots)
{
    return knots * 0.51444444444;
}

float UnitConverter::metersPerSecondToMilesPerHour(float mPerSec)
{
    return mPerSec * 2.2369362920544;
}

float UnitConverter::metersPerSecondToKnots(float mPerSec)
{
    return mPerSec * 1.9438444924574;
}

float UnitConverter::milesPerHourToKilometersPerHour(float miPerH)
{
    return miPerH * 1.609344;
}

float UnitConverter::KilometersToMiles(float km)
{
    return km * 0.621371192;
}

float UnitConverter::MilesToKilometers\(float mi)
{
    return mi * 1.609344;
}


