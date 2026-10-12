#ifndef IGCREPLAYSAMPLE_H
#define IGCREPLAYSAMPLE_H

#include <QDateTime>
#include <QMap>
#include "NavigationUtils/Coord.h"
#include "UnitsUtils/Height.h"
#include "UnitsUtils/Speed.h"
#include "UnitsUtils/Degree.h"

// Value object: raw fields have read-only access; derived values are separate.
class IgcReplaySample
{
public:
    enum class FixValidity { Valid, Invalid };
    IgcReplaySample(qint64 flightTimeMs, const QDateTime &utc, const Coord &coord,
                    FixValidity validity, bool hasPressure, Height pressure,
                    bool hasGps, Height gps, const QMap<QString, QString> &extensions)
        : mFlightTimeMs(flightTimeMs), mUtc(utc), mCoord(coord), mValidity(validity),
          mHasPressure(hasPressure), mPressure(pressure), mHasGps(hasGps), mGps(gps),
          mExtensions(extensions) {}

    qint64 flightTimeMs() const { return mFlightTimeMs; }
    bool hasUtc() const { return mUtc.isValid(); }
    const QDateTime &utc() const { return mUtc; }
    const Coord &coord() const { return mCoord; }
    FixValidity validity() const { return mValidity; }
    bool hasPressureAltitude() const { return mHasPressure; }
    Height pressureAltitude() const { return mPressure; }
    bool hasGpsAltitude() const { return mHasGps; }
    Height gpsAltitude() const { return mGps; }
    const QMap<QString, QString> &extensions() const { return mExtensions; }

private:
    qint64 mFlightTimeMs;
    QDateTime mUtc;
    Coord mCoord;
    FixValidity mValidity;
    bool mHasPressure;
    Height mPressure;
    bool mHasGps;
    Height mGps;
    QMap<QString, QString> mExtensions;
};

struct IgcReplayDerivedValues
{
    enum class AltitudeSource { None, Pressure, Gps };
    bool hasGroundSpeed = false;
    Speed groundSpeed;
    bool hasCourse = false;
    Angle course;
    bool hasVerticalSpeed = false;
    Speed verticalSpeed;
    AltitudeSource altitudeSource = AltitudeSource::None;
};

// A null predecessor represents the first point. Call on adjacent retained
// samples: V records remain in the reader output to break the derivative chain.
IgcReplayDerivedValues deriveIgcReplayValues(const IgcReplaySample *previous,
                                            const IgcReplaySample &current);

#endif
