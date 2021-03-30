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

#include "UnitManager.h"
#include "Application/VarioQSettings.h"
#include "UnitConverter.h"

QString SystemSpeed::prefferedUnit()
{
    VarioQSettings settings;
    return settings.value("UnitManager/SystemSpeed","kmh").toString();
}

void SystemSpeed::setPrefferedUnit(QString unit)
{
    VarioQSettings settings;
    settings.setValue("UnitManager/SystemSpeed",unit);
}

QStringList SystemSpeed::unitList()
{
    QStringList list;
    list.append("kmh");
    list.append("mph");
    list.append("kts");
    return list;
}

SystemSpeed::SystemSpeed(float siValue)
{
    mValue = siValue;
}

void SystemSpeed::setValue(float siValue)
{
    mValue = siValue;
}

void SystemSpeed::setValuePrefferedFormat(float value)
{
    if(getPrefferedFormat() == "kmh")
    {
        mValue = UnitConverter::kilometersPerHourToMetersPerSecond(value);
    }
    if(getPrefferedFormat() == "mph")
    {
        mValue = UnitConverter::milesPerHourToMetersPerSecond(value);
    }
    if(getPrefferedFormat() == "kts")
    {
        mValue = UnitConverter::KnotsToMetersPerSecond(value);
    }
}

float SystemSpeed::getValuePrefferedFormat()
{
    if(getPrefferedFormat() == "kmh")
    {
        return UnitConverter::metersPerSecondToKilometersPerHour(mValue);
    }
    if(getPrefferedFormat() == "mph")
    {
        return UnitConverter::metersPerSecondToMilesPerHour(mValue);
    }
    if(getPrefferedFormat() == "kts")
    {
        return UnitConverter::metersPerSecondToKnots(mValue);
    }
    return 0;
}

QString SystemSpeed::getPrefferedFormat()
{
    return SystemSpeed::prefferedUnit();
}

float SystemSpeed::value()
{
    return mValue;
}

QString SystemVerticalSpeed::prefferedUnit()
{
    VarioQSettings settings;
    return settings.value("UnitManager/SystemVerticalSpeed","mps").toString();
}

void SystemVerticalSpeed::setPrefferedUnit(QString unit)
{
    VarioQSettings settings;
    settings.setValue("UnitManager/SystemVerticalSpeed",unit);
}

QStringList SystemVerticalSpeed::unitList()
{
    QStringList list;
    list.append("mps");
    list.append("ftpm");
    return list;
}

SystemVerticalSpeed::SystemVerticalSpeed(float siValue)
{
    mValue = siValue;
}

void SystemVerticalSpeed::setValue(float siValue)
{
    mValue = siValue;
}

void SystemVerticalSpeed::setValuePrefferedFormat(float value)
{
    if(getPrefferedFormat() == "mps")
    {
        mValue = value;
    }
    if(getPrefferedFormat() == "ftpm")
    {
        mValue = UnitConverter::feetsPerMinuteToMetersPerSecond(value);
    }
}

float SystemVerticalSpeed::getValuePrefferedFormat()
{
    if(getPrefferedFormat() == "mps")
    {
        return mValue;
    }
    if(getPrefferedFormat() == "ftpm")
    {
        return UnitConverter::metersPerSecondToFeetsPerMinute(mValue);
    }
    return 0;
}

QString SystemVerticalSpeed::getPrefferedFormat()
{
    return SystemVerticalSpeed::prefferedUnit();
}

float SystemVerticalSpeed::value()
{
    return mValue;
}

QString SystemHeight::prefferedUnit()
{
    VarioQSettings settings;
    return settings.value("UnitManager/SystemHeight","m").toString();
}

void SystemHeight::setPrefferedUnit(QString unit)
{
    VarioQSettings settings;
    settings.setValue("UnitManager/SystemHeight",unit);
}

QStringList SystemHeight::unitList()
{
    QStringList list;
    list.append("m");
    list.append("ft");
    return list;
}

SystemHeight::SystemHeight(float siValue)
{
    mValue = siValue;
}

void SystemHeight::setValue(float siValue)
{
    mValue = siValue;
}

void SystemHeight::setValuePrefferedFormat(float value)
{
    if(getPrefferedFormat() == "m")
    {
        mValue = value;
    }
    if(getPrefferedFormat() == "ft")
    {
        mValue = UnitConverter::feetsToMeters(value);
    }
}

float SystemHeight::getValuePrefferedFormat()
{
    if(getPrefferedFormat() == "m")
    {
        return mValue;
    }
    if(getPrefferedFormat() == "ft")
    {
        return UnitConverter::metersToFeets(mValue);
    }
    return 0;
}

QString SystemHeight::getPrefferedFormat()
{
    return SystemHeight::prefferedUnit();
}

float SystemHeight::value()
{
    return mValue;
}

QString SystemDistance::prefferedUnit()
{
    VarioQSettings settings;
    return settings.value("UnitManager/SystemDistance","km").toString();
}

void SystemDistance::setPrefferedUnit(QString unit)
{
    VarioQSettings settings;
    settings.setValue("UnitManager/SystemDistance",unit);
}

QStringList SystemDistance::unitList()
{
    QStringList list;
    list.append("km");
    list.append("mi");
    return list;
}

SystemDistance::SystemDistance(float siValue)
{
    mValue = siValue;
}

void SystemDistance::setValue(float siValue)
{
    mValue = siValue;
}

void SystemDistance::setValuePrefferedFormat(float value)
{
    if(getPrefferedFormat() == "km")
    {
        mValue = value;
    }
    if(getPrefferedFormat() == "mi")
    {
        mValue = UnitConverter::MilesToKilometers(value);
    }
}

float SystemDistance::getValuePrefferedFormat()
{
    if(getPrefferedFormat() == "km")
    {
        return UnitConverter::metersToKilometers(mValue);
    }
    if(getPrefferedFormat() == "mi")
    {
        return UnitConverter::metersToMiles(mValue);
    }
    return 0;
}

QString SystemDistance::getPrefferedFormat()
{
    return SystemDistance::prefferedUnit();
}

float SystemDistance::value()
{
    return mValue;
}

SystemCoord::CoordInputFormat SystemCoord::prefferedUnit()
{
    VarioQSettings settings;
    return static_cast<CoordInputFormat>(settings.value("UnitManager/SystemCoord",CoordInputFormat::Decimal).toInt());
}

void SystemCoord::setPrefferedUnit(SystemCoord::CoordInputFormat unit)
{
    VarioQSettings settings;
    settings.setValue("UnitManager/SystemCoord",unit);
}

QStringList SystemCoord::unitList()
{
    QStringList list;
    list.append("Decimal");
    list.append("DMS");
    return list;
}
