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

#ifndef UNITCONVERTER_H
#define UNITCONVERTER_H


class UnitConverter
{
public:
    UnitConverter();
    static float metersPerSecondToFeetsPerMinute(float mPerSec);
    static float metersPerSecondToKilometersPerHour(float mPerSec);
    static float kilometersPerHourToKnots(float kmPerH);
    static float kilometersPerHourToMilesPerHour(float kmPerH);
    static float kilometersPerHourToMetersPerSecond(float kmPerH);
    static float milesPerHourToMetersPerSecond(float miPerh);
    static float KnotsToMetersPerSecond(float knots);
    static float metersPerSecondToMilesPerHour(float mPerSec);
    static float metersPerSecondToKnots(float mPerSec);

    static float metersToFeets(float m);

    static float KnotsToKmetersPerHour(float knots);
    static float metersToMiles(float m);
    static float metersToKilometers(float m);

    static float milesPerHourToKilometersPerHour(float miPerH);
    static float KilometersToMiles(float km);
    static float MilesToKilometers(float mi);
    static float feetsPerMinuteToMetersPerSecond(float ftPerMinute);
    static float feetsToMeters(float ft);
};

#endif // UNITCONVERTER_H
