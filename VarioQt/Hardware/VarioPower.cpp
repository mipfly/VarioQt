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
int32_t VarioPower::mSmoothedUv     = 0;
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

/* Low-pass the voltage before it reaches the curve. At the 1 Hz $GBAT rate this
   is roughly a 30 s time constant: long enough to ride out the tens of millivolts
   a beep or a WiFi burst pulls down, short enough to follow a real discharge that
   takes hours. */
void VarioPower::updateSmoothedVoltage(int32_t uv)
{
    if(uv <= 0)return;
    if(mSmoothedUv <= 0) { mSmoothedUv = uv; return; }   // first sample: jump to it
    mSmoothedUv += (uv - mSmoothedUv) / 30;
}

void VarioPower::setNmeaBatteryVoltage(int32_t voltageUv)
{
    updateSmoothedVoltage(voltageUv);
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


/* State-of-charge curve measured on the instrument itself (battery run logged
   through raw.bat, ~1 Hz): state of charge against terminal voltage in 10 mV
   steps from 3.14 V to 4.12 V, stored as tenths of a percent.

   It is a loaded curve — taken with the device running — so it already carries
   the instrument's own IR drop, which is what makes it usable directly. It is
   also strongly non-linear: flat from 4.12 down to about 3.65 V, then falling
   3% per 10 mV around 3.56 V, which is why the reading is smoothed before it is
   looked up. Beeps pull 600 mA and sag the rail by tens of millivolts; without
   smoothing the gauge would jump several percent every time the vario chirped. */
static const uint16_t SOC_TENTHS[] = {
       4,    5,    7,    8,    9,   11,   12,   14,   16,   17,
      19,   21,   23,   25,   27,   29,   32,   36,   39,   44,
      50,   58,   71,   85,   99,  112,  123,  132,  143,  152,
     159,  166,  177,  199,  221,  234,  250,  267,  288,  311,
     338,  366,  396,  421,  446,  467,  488,  506,  521,  539,
     557,  568,  579,  589,  597,  606,  614,  621,  629,  636,
     643,  651,  658,  666,  674,  683,  695,  706,  716,  726,
     734,  745,  754,  764,  774,  783,  793,  802,  811,  820,
     830,  839,  850,  863,  871,  880,  889,  901,  911,  921,
     931,  941,  952,  962,  973,  981,  988,  995,  999,
};
static const int32_t SOC_MIN_UV  = 3140000;   // first table entry
static const int32_t SOC_STEP_UV = 10000;     // 10 mV per entry
static const int     SOC_COUNT   = (int)(sizeof(SOC_TENTHS)/sizeof(SOC_TENTHS[0]));

// Voltage -> tenths of a percent, linearly interpolated between table steps.
static int socTenthsFromVoltage(int32_t uv)
{
    if(uv <= SOC_MIN_UV)
        return SOC_TENTHS[0];

    const int32_t maxUv = SOC_MIN_UV + (int32_t)(SOC_COUNT - 1) * SOC_STEP_UV;
    if(uv >= maxUv)
        return 1000;              // at or above the top of the curve: full

    const int32_t rel = uv - SOC_MIN_UV;
    const int     i   = (int)(rel / SOC_STEP_UV);
    const int32_t frac= rel % SOC_STEP_UV;

    const int a = SOC_TENTHS[i];
    const int b = SOC_TENTHS[i + 1];
    return a + (int)(((int64_t)(b - a) * frac) / SOC_STEP_UV);
}

int16_t VarioPower::GetBatteryCapacityPercent()
{
    // Derived from the measured discharge curve rather than from the level the
    // firmware reports: that level came from a generic estimate, this curve was
    // measured on this hardware. The straight-line 3.15-4.05 V interpolation it
    // replaced was wrong nearly everywhere — it read ~50%% at 3.60 V, where the
    // battery is actually at 48.8%% but falling five times faster than linear.
    int32_t uv = GetBatteryVoltageNow();

    if (uv <= 0)
    {
        // No voltage from either source: fall back to whatever the firmware said.
        if (mNmeaAvailable)
            return mNmeaLevelPercent;
        return 0;
    }

    if (!mNmeaAvailable)
        updateSmoothedVoltage(uv);   // NMEA path is smoothed as samples arrive

    const int32_t smooth = (mSmoothedUv > 0) ? mSmoothedUv : uv;
    return (int16_t)((socTenthsFromVoltage(smooth) + 5) / 10);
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
#ifndef VARIOQT_DESKTOP
    std::ofstream f(pathTo("control/reset_charge_counter"));
    f << "0";
    f.flush();
    f << "1";
    f.flush();
#endif
}
