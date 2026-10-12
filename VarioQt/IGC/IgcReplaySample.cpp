#include "IgcReplaySample.h"
#include <cmath>

IgcReplayDerivedValues deriveIgcReplayValues(const IgcReplaySample *previous,
                                            const IgcReplaySample &current)
{
    IgcReplayDerivedValues result;
    const qint64 MaxDerivedGapMs = 5000;
    if (!previous || previous->validity() != IgcReplaySample::FixValidity::Valid
            || current.validity() != IgcReplaySample::FixValidity::Valid
            || previous->flightTimeMs() < 0
            || current.flightTimeMs() <= previous->flightTimeMs())
        return result;
    const qint64 dtMs = current.flightTimeMs() - previous->flightTimeMs();
    if (dtMs > MaxDerivedGapMs) return result;
    const double dtSeconds = double(dtMs) / 1000.0;
    const double distance = previous->coord().distanceSphere(current.coord()).toMeters();
    if (std::isfinite(distance) && distance >= 0.0) {
        result.hasGroundSpeed = true;
        result.groundSpeed = Speed(float(distance / dtSeconds));
        if (distance > 0.0) {
            const double radians = previous->coord().bearingTo(current.coord());
            const double fullTurn = 2.0 * std::acos(-1.0);
            double normalized = std::fmod(radians, fullTurn);
            if (normalized < 0.0) normalized += fullTurn;
            // Angle stores float radians; avoid rounding a tiny negative bearing
            // up to a full turn when converting into the existing unit type.
            if (std::isfinite(normalized)) {
                const float stored = float(normalized);
                result.course = Angle::fromRadians(stored >= float(fullTurn) ? 0.0f : stored);
                result.hasCourse = true;
            }
        }
    }
    double delta = 0.0;
    if (previous->hasPressureAltitude() && current.hasPressureAltitude()) {
        delta = double(current.pressureAltitude().toMeters())
                - double(previous->pressureAltitude().toMeters());
        result.altitudeSource = IgcReplayDerivedValues::AltitudeSource::Pressure;
    } else if (previous->hasGpsAltitude() && current.hasGpsAltitude()) {
        delta = double(current.gpsAltitude().toMeters())
                - double(previous->gpsAltitude().toMeters());
        result.altitudeSource = IgcReplayDerivedValues::AltitudeSource::Gps;
    }
    if (result.altitudeSource != IgcReplayDerivedValues::AltitudeSource::None) {
        result.hasVerticalSpeed = true;
        result.verticalSpeed = Speed(float(delta / dtSeconds));
    }
    return result;
}
