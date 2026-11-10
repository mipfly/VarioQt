#ifndef THERMALRENDERINGSTATE_H
#define THERMALRENDERINGSTATE_H

#include <QtGlobal>
#include <cmath>

// Presentation-only flow filter. No flight observations/history are owned here.
// Advance from source notifications, never from paintEvent or a refresh timer.
struct ThermalWindFlow
{
    double x = 0, y = 0;
    qint64 atMs = -1;
    void reset() { x = y = 0; atMs = -1; }
    void observe(qint64 now, bool available, double speed, double fromRadians, double referenceMs)
    {
        if (!available || now < 0 || !std::isfinite(speed) || !std::isfinite(fromRadians)) {
            reset(); return;
        }
        const double fx = -speed * std::cos(fromRadians), fy = -speed * std::sin(fromRadians);
        if (atMs < 0 || now < atMs || now - atMs > 5000) { x = fx; y = fy; }
        else if (now > atMs) {
            // Preserve the old 0.12 ease at its nominal display interval.
            const double alpha = 1 - std::pow(1 - 0.12, double(now - atMs) / referenceMs);
            x += alpha * (fx - x); y += alpha * (fy - y);
        }
        atMs = now;
    }
};
#endif
