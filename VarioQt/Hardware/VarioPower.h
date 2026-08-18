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

#ifndef VARIOPOWER_H
#define VARIOPOWER_H

#include <cstdint>
#include <string>

class VarioPower
{
public:
    const int32_t voltageFull  = 4050000;   // µV
    const int32_t voltageEmpty = 3150000;   // µV
    const int32_t chargeTotal  = 5500000;

    static bool chargeReseted;

    VarioPower();
    ~VarioPower();

    // ---------- sysfs-based API (unchanged) ----------
    int16_t     GetBatteryCapacityPercent();
    int32_t     GetBatteryVoltageNow();
    std::string GetBatteryStatus();
    int32_t     GetBatteryChargeNow();
    int32_t     GetBatteryAmperageNow();
    void        ResetBatteryCharge();

    // ---------- NMEA $GBAT feed ----------
    // Call these slots (or connect NmeaParser signals directly) to keep the
    // internal NMEA shadow up-to-date.  When sysfs is unavailable the getters
    // above will automatically fall back to these values.
    static void setNmeaBatteryVoltage(int32_t voltageUv);   // microvolts
    static void setNmeaBatteryLevel(int16_t levelPercent);  // 0-100
    static void setNmeaBatteryCharging(bool charging);

    // Convenience: update all three fields in one call
    static void setNmeaBatteryData(int32_t voltageUv, int16_t levelPercent, bool charging);

    // Returns true once at least one $GBAT sentence has been received
    bool isNmeaDataAvailable() const { return mNmeaAvailable; }

private:
    // Voltage low-passed before the state-of-charge lookup, so the gauge does not
    // step several percent every time a beep sags the rail. See the curve comment
    // in VarioPower.cpp.
    static void updateSmoothedVoltage(int32_t uv);
    static int32_t mSmoothedUv;

    // Shadow values populated from $GBAT NMEA sentences.
    // Static so that any VarioPower instance shares the same data —
    // no singleton needed; just connect NmeaParser signals to any instance.
    static bool    mNmeaAvailable;
    static int32_t mNmeaVoltageUv;
    static int16_t mNmeaLevelPercent;
    static bool    mNmeaCharging;

    // Returns true when the sysfs voltage file exists and yields a plausible
    // non-zero reading.  Used internally to decide whether to fall back to NMEA.
    bool readSysFsVoltage(int32_t &outUv) const;
};

#endif // VARIOPOWER_H
