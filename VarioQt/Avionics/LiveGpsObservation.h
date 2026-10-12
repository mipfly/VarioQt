#ifndef LIVEGPSOBSERVATION_H
#define LIVEGPSOBSERVATION_H
#include "FlightAcquisition.h"

// Owned router publication, not carried Aircraft state. Receipt time is the
// application's monotonic ingress time, NOT proof of physical GNSS freshness.
struct LiveGpsObservation {
    enum class Status { Qualified, InvalidFix, InvalidCoordinate, MissingFixTime,
        Unidentified, Stale, Duplicate, OutOfOrder, SourceUnavailable, IdentityExhausted };
    FlightSourceToken source;
    quint64 observationId = 0; // router lifetime sequence, including rejections
    qint64 publishedAtMs = -1;
    qint64 fixSequenceTimeMs = -1; // ordered GGA time marker, conservatively unwrapped
    double latitudeDegrees = 0, longitudeDegrees = 0;
    Status status = Status::Unidentified;
};
Q_DECLARE_METATYPE(LiveGpsObservation)
#endif
