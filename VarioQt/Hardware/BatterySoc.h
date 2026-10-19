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

#ifndef BATTERY_SOC_H
#define BATTERY_SOC_H
#include <cstdint>

// Single authoritative calibration shared by legacy VarioPower and BatteryProvider.
// Header-only so extraction adds no production link/build integration requirement.
namespace BatterySoc {
/* State-of-charge curve measured on the instrument itself (battery run logged
   through raw.bat, ~1 Hz): state of charge against terminal voltage in 10 mV
   steps from 3.14 V to 4.12 V, stored as tenths of a percent.

   It is a loaded curve — taken with the device running — so it already carries
   the instrument's own IR drop, which is what makes it usable directly. It is
   also strongly non-linear: flat from 4.12 down to about 3.65 V, then falling
   3% per 10 mV around 3.56 V, which is why the reading is smoothed before it is
   looked up. Beeps pull 600 mA and sag the rail by tens of millivolts; without
   smoothing the gauge would jump several percent every time the vario chirped. */
// Voltage -> tenths of a percent, linearly interpolated between table steps.
inline int tenthsFromVoltage(int32_t uv)
{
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

inline int percentFromVoltage(int32_t uv)
{
    return (tenthsFromVoltage(uv) + 5) / 10;
}
} // namespace BatterySoc
#endif
