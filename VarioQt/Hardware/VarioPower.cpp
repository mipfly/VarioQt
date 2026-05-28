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

#include "VarioPower.h"

#include <string>
#include <sstream>
#include <fstream>

#include <QtDebug>

#ifdef __ARMEL__
static const std::string SysFS_Base = "/sys/power/axp_pmu";
#else
static const std::string SysFS_Base = "";
#endif

static std::string pathTo(const std::string &value)
{
    return SysFS_Base + "/" + value;
}

bool VarioPower::chargeReseted = false;

// NMEA shadow — shared across all instances
bool    VarioPower::mNmeaAvailable    = false;
int32_t VarioPower::mNmeaVoltageUv    = 0;
int16_t VarioPower::mNmeaLevelPercent = 0;
bool    VarioPower::mNmeaCharging     = false;

VarioPower::VarioPower()
{
}

VarioPower::~VarioPower()
{
}

// ---------------------------------------------------------------------------
// NMEA $GBAT setters
// ---------------------------------------------------------------------------

void VarioPower::setNmeaBatteryVoltage(int32_t voltageUv)
{
    mNmeaVoltageUv = voltageUv;
    mNmeaAvailable = true;
}

void VarioPower::setNmeaBatteryLevel(int16_t levelPercent)
{
    mNmeaLevelPercent = levelPercent;
    mNmeaAvailable    = true;
}

void VarioPower::setNmeaBatteryCharging(bool charging)
{
    mNmeaCharging  = charging;
    mNmeaAvailable = true;
}

void VarioPower::setNmeaBatteryData(int32_t voltageUv, int16_t levelPercent, bool charging)
{
    mNmeaVoltageUv    = voltageUv;
    mNmeaLevelPercent = levelPercent;
    mNmeaCharging     = charging;
    mNmeaAvailable    = true;
}

// ---------------------------------------------------------------------------
// Internal helper: try to read voltage from sysfs
// ---------------------------------------------------------------------------

bool VarioPower::readSysFsVoltage(int32_t &outUv) const
{
    std::ifstream f(pathTo("battery/voltage"));
    if (!f.is_open()) return false;

    int32_t val = 0;
    f >> val;
    if (!f || val <= 0) return false;

    outUv = val;
    return true;
}

// ---------------------------------------------------------------------------
// Public API – sysfs first, NMEA shadow as fallback
// ---------------------------------------------------------------------------

int16_t VarioPower::GetBatteryCapacityPercent()
{
    // Prefer the level reported directly by the firmware over the voltage-based
    // estimate, as the firmware has access to a coulomb counter / fuel gauge.
    if (mNmeaAvailable)
        return mNmeaLevelPercent;

    // No NMEA data yet – derive from sysfs voltage
    int32_t voltageNow = GetBatteryVoltageNow();
    int32_t voltageRange = voltageFull - voltageEmpty;

    float unity = static_cast<float>(voltageNow - voltageEmpty)
                  / static_cast<float>(voltageRange);
    if (unity > 1.0f) unity = 1.0f;
    if (unity < 0.0f) unity = 0.0f;

    return static_cast<int16_t>(unity * 100.0f);
}

int32_t VarioPower::GetBatteryVoltageNow()
{
    int32_t val = 0;
    if (readSysFsVoltage(val))
        return val;

    // sysfs unavailable – use NMEA shadow
    if (mNmeaAvailable)
        return mNmeaVoltageUv;

    return 0;
}

std::string VarioPower::GetBatteryStatus()
{
    // Try sysfs first
    std::ifstream f(pathTo("battery/charging"));
    if (f.is_open())
    {
        int val = 0;
        f >> val;
        if (f)
            return (val == 1) ? "Charging" : "Discharging";
    }

    // Fall back to NMEA shadow
    if (mNmeaAvailable)
        return mNmeaCharging ? "Charging" : "Discharging";

    return "Unknown";
}

int32_t VarioPower::GetBatteryChargeNow()
{
    int32_t val = 0;
    std::ifstream f(pathTo("battery/charge"));
    f >> val;
    return val;
}

int32_t VarioPower::GetBatteryAmperageNow()
{
    int32_t val = 0;
    std::ifstream f(pathTo("battery/amperage"));
    f >> val;
    return val;
}

void VarioPower::ResetBatteryCharge()
{
    std::ofstream f(pathTo("control/reset_charge_counter"));
    f << "0";
    f.flush();
    f << "1";
    f.flush();
}
