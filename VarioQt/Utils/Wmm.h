#ifndef WMM_H
#define WMM_H

/* World Magnetic Model 2025 (NOAA NCEI / BGS), valid 2025.0-2030.0.

   The magnetic field at a position and date: declination (to turn a magnetic
   heading into a true one), inclination (dip) and strength (used to check a
   magnetometer calibration). Spherical harmonics to degree 12, as in the
   model's technical report; checked against the official test values in
   tests/wmm_test.cpp. Typical accuracy of the model itself is ~0.4 deg in
   declination at mid latitudes. */
namespace Wmm {

struct Field
{
    double declinationDeg = 0; // + = magnetic north east of true north
    double inclinationDeg = 0; // + = field points down
    double totalNt = 0;        // F
    double horizontalNt = 0;   // H
    double northNt = 0, eastNt = 0, downNt = 0;
};

// Geodetic latitude/longitude in degrees, height above the WGS84 ellipsoid in
// km, decimal year (e.g. 2026.96).
Field compute(double latDeg, double lonDeg, double heightKm, double decimalYear);

double decimalYear(int year, int dayOfYear);    // dayOfYear 1-based
bool inValidity(double decimalYear);            // 2025.0 <= y < 2030.0
}

#endif // WMM_H
