#include "Wmm.h"
#include "WmmCoefficients.h"

#include <cmath>

namespace Wmm {
namespace {
const double Pi = 3.14159265358979323846;
const double Deg = Pi / 180.0;
const double A_WGS84 = 6378.137;               // km
const double F_WGS84 = 1.0 / 298.257223563;
const double E2 = F_WGS84 * (2.0 - F_WGS84);
const double R_REF = 6371.2;                    // geomagnetic reference radius, km
const int N = WmmData::MaxDegree;
}

double decimalYear(int year, int dayOfYear)
{
    const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    return year + (dayOfYear - 1) / (leap ? 366.0 : 365.0);
}

bool inValidity(double y)
{
    return y >= WmmData::Epoch && y < WmmData::Epoch + 5.0;
}

Field compute(double latDeg, double lonDeg, double heightKm, double year)
{
    // Coefficients at the date
    double g[N + 1][N + 1] = {}, h[N + 1][N + 1] = {};
    const double dt = year - WmmData::Epoch;
    for (int i = 0; i < WmmData::CoefCount; ++i) {
        const WmmData::Coef &c = WmmData::Coefs[i];
        g[c.n][c.m] = c.g + dt * c.gd;
        h[c.n][c.m] = c.h + dt * c.hd;
    }

    // Geodetic -> geocentric spherical
    const double phi = latDeg * Deg, lambda = lonDeg * Deg;
    const double sinPhi = std::sin(phi), cosPhi = std::cos(phi);
    const double rc = A_WGS84 / std::sqrt(1.0 - E2 * sinPhi * sinPhi);
    const double p = (rc + heightKm) * cosPhi;
    const double z = (rc * (1.0 - E2) + heightKm) * sinPhi;
    const double r = std::sqrt(p * p + z * z);
    const double phiC = std::asin(z / r);        // geocentric latitude
    const double theta = Pi / 2.0 - phiC;          // colatitude
    const double ct = std::cos(theta), st = std::sin(theta);

    // Schmidt semi-normalised associated Legendre functions P[n][m](cos theta)
    // and their derivatives with respect to theta
    double P[N + 1][N + 1] = {}, dP[N + 1][N + 1] = {};
    P[0][0] = 1.0;
    for (int m = 1; m <= N; ++m)
        P[m][m] = (m == 1 ? 1.0 : std::sqrt((2.0 * m - 1.0) / (2.0 * m))) * st * P[m - 1][m - 1];
    for (int m = 0; m <= N; ++m) {
        for (int n = m + 1; n <= N; ++n) {
            const double k1 = (2.0 * n - 1.0) * ct * P[n - 1][m];
            const double k2 = n >= 2 && n - 2 >= m ? std::sqrt(double((n - 1) * (n - 1) - m * m)) * P[n - 2][m] : 0.0;
            P[n][m] = (k1 - k2) / std::sqrt(double(n * n - m * m));
        }
    }
    // sin(theta) dP/dtheta = n cos(theta) P(n,m) - sqrt(n^2 - m^2) P(n-1,m)
    for (int n = 1; n <= N; ++n)
        for (int m = 0; m <= n; ++m) {
            const double prev = m <= n - 1 ? std::sqrt(double(n * n - m * m)) * P[n - 1][m] : 0.0;
            dP[n][m] = (n * ct * P[n][m] - prev) / st;
        }

    double X = 0, Y = 0, Z = 0;
    double ratio = R_REF / r, rn = ratio * ratio; // (a/r)^(n+2), from n = 1
    for (int n = 1; n <= N; ++n) {
        rn *= ratio;
        double sx = 0, sy = 0, sz = 0;
        for (int m = 0; m <= n; ++m) {
            const double cm = std::cos(m * lambda), sm = std::sin(m * lambda);
            const double gh = g[n][m] * cm + h[n][m] * sm;
            sx += gh * dP[n][m];
            sy += m * (g[n][m] * sm - h[n][m] * cm) * P[n][m];
            sz += gh * P[n][m];
        }
        X += rn * sx;
        Y += rn * sy;
        Z -= (n + 1) * rn * sz;
    }
    Y /= st;

    // Geocentric -> geodetic components
    const double psi = phiC - phi;
    Field f;
    f.northNt = X * std::cos(psi) - Z * std::sin(psi);
    f.eastNt = Y;
    f.downNt = X * std::sin(psi) + Z * std::cos(psi);
    f.horizontalNt = std::sqrt(f.northNt * f.northNt + f.eastNt * f.eastNt);
    f.totalNt = std::sqrt(f.horizontalNt * f.horizontalNt + f.downNt * f.downNt);
    f.declinationDeg = std::atan2(f.eastNt, f.northNt) / Deg;
    f.inclinationDeg = std::atan2(f.downNt, f.horizontalNt) / Deg;
    return f;
}
} // namespace Wmm
