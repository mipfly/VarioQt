#include "IgcFrameAdapter.h"
#include <cmath>
#include <limits>

namespace {
using F = FlightDataFrame;
using A = IgcReplayReader::AltitudeAvailability;
using D = IgcReplayReader::AltitudeDatum;
using R = F::AltitudeReference;

bool metadataReference(const IgcReplayReader::AltitudeMetadata &metadata,
                       bool gps, bool &usable, R &reference)
{
    usable = false;
    reference = R::Unknown;
    switch (metadata.availability) {
    case A::Absent:
    case A::Invalid:
        return metadata.datum == D::Unknown;
    case A::Unspecified:
        usable = true;
        return metadata.datum == D::Unknown;
    case A::Recorded:
        usable = true;
        switch (metadata.datum) {
        case D::Unknown: return true;
        case D::Wgs84Ellipsoid:
            reference = R::GnssEllipsoid;
            return gps;
        case D::Geoid:
            reference = R::DeviceReportedMsl;
            return gps;
        case D::StandardPressure:
            reference = R::IsaPressure;
            return !gps;
        case D::MeanSeaLevel:
            reference = R::DeviceReportedMsl;
            return !gps;
        }
    }
    return false; // Corrupt manually constructed enum/channel combinations.
}

bool validSample(const IgcReplaySample &sample)
{
    const auto &coord = sample.coord();
    return sample.flightTimeMs() >= 0 && coord.isValid()
            && std::isfinite(coord.getLat().toDouble())
            && std::isfinite(coord.getLon().toDouble())
            && std::abs(coord.getLat().toDouble()) <= 90
            && std::abs(coord.getLon().toDouble()) <= 180
            && (sample.validity() == IgcReplaySample::FixValidity::Valid
                || sample.validity() == IgcReplaySample::FixValidity::Invalid)
            && (!sample.hasUtc() || sample.utc().timeSpec() == Qt::UTC)
            && (!sample.hasGpsAltitude() || std::isfinite(sample.gpsAltitude().toMeters()))
            && (!sample.hasPressureAltitude()
                || std::isfinite(sample.pressureAltitude().toMeters()));
}

IgcReplaySample qualified(const IgcReplaySample &sample, bool gps, bool pressure)
{
    // Strip opaque extensions and unusable altitude channels before calling the
    // actual derivative helper. Raw snapshot flags/values are never modified.
    return IgcReplaySample(sample.flightTimeMs(), sample.utc(), sample.coord(),
        sample.validity(), pressure && sample.hasPressureAltitude(),
        sample.pressureAltitude(), gps && sample.hasGpsAltitude(),
        sample.gpsAltitude(), {});
}

IgcFrameAdapter::Result failure(IgcFrameAdapter::Error error)
{
    IgcFrameAdapter::Result result;
    result.error = error;
    return result;
}
}

IgcFrameAdapter::Result IgcFrameAdapter::convert(
        const IgcReplayReader::Result &recording, int retainedIndex,
        const FlightSourceToken &source, quint64 firstObservationId)
{
    if (!recording.ok || recording.samples.isEmpty())
        return failure(Error::InvalidRecording);
    if (retainedIndex < 0 || retainedIndex >= recording.samples.size())
        return failure(Error::IndexOutOfRange);
    if (source.origin != FlightSourceOrigin::Replay || source.receivedAtMs < -1)
        return failure(Error::InvalidSource);
    if (!firstObservationId) return failure(Error::InvalidIdentity);
    if (quint64(retainedIndex) > std::numeric_limits<quint64>::max() - firstObservationId)
        return failure(Error::IdentityOverflow);

    bool gpsUsable, pressureUsable;
    R gpsReference, pressureReference;
    if (!metadataReference(recording.gpsAltitudeMetadata, true, gpsUsable, gpsReference)
            || !metadataReference(recording.pressureAltitudeMetadata, false,
                                  pressureUsable, pressureReference))
        return failure(Error::InvalidMetadata);

    const auto &sample = recording.samples.at(retainedIndex);
    const auto *previous = retainedIndex ? &recording.samples.at(retainedIndex - 1) : nullptr;
    if (!validSample(sample) || (previous && !validSample(*previous)))
        return failure(Error::InvalidSample);
    if (previous && sample.flightTimeMs() < previous->flightTimeMs())
        return failure(Error::BackwardsTime);

    F::Fields fields;
    fields.position = F::Field<F::Position>::available(
        F::Position(sample.coord().getLat().toDouble(), sample.coord().getLon().toDouble()),
        F::Provenance::Recorded);
    fields.gpsAltitude = F::Field<F::Altitude>::unavailable();
    fields.barometricAltitude = F::Field<F::Altitude>::unavailable();
    if (gpsUsable && sample.hasGpsAltitude())
        fields.gpsAltitude = F::Field<F::Altitude>::available(
            F::Altitude(sample.gpsAltitude().toMeters(), gpsReference), F::Provenance::Recorded);
    if (pressureUsable && sample.hasPressureAltitude())
        fields.barometricAltitude = F::Field<F::Altitude>::available(
            F::Altitude(sample.pressureAltitude().toMeters(), pressureReference), F::Provenance::Recorded);
    fields.groundSpeed = F::Field<double>::unavailable();
    fields.course = F::Field<double>::unavailable();
    fields.rawVerticalSpeed = F::Field<double>::unavailable();
    fields.hdop = F::Field<double>::unavailable();
    fields.geoidSeparation = F::Field<double>::unavailable();
    fields.dynamicPressure = F::Field<double>::unavailable();

    const bool valid = sample.validity() == IgcReplaySample::FixValidity::Valid;
    auto continuity = valid && !previous ? F::Continuity::NoPredecessor : F::Continuity::Break;
    F::Interval interval;
    if (previous && valid && previous->validity() == IgcReplaySample::FixValidity::Valid
            && sample.flightTimeMs() > previous->flightTimeMs()
            && sample.flightTimeMs() - previous->flightTimeMs() <= 5000) {
        continuity = F::Continuity::Continuous;
        const auto currentQualified = qualified(sample, gpsUsable, pressureUsable);
        const auto previousQualified = qualified(*previous, gpsUsable, pressureUsable);
        const auto derived = deriveIgcReplayValues(&previousQualified, currentQualified);
        if ((derived.hasGroundSpeed && !std::isfinite(derived.groundSpeed.value()))
                || (derived.hasCourse && !std::isfinite(derived.course.value()))
                || (derived.hasVerticalSpeed && !std::isfinite(derived.verticalSpeed.value())))
            return failure(Error::NonFiniteDerivative);
        if (derived.hasGroundSpeed)
            fields.groundSpeed = F::Field<double>::available(derived.groundSpeed.value(),
                                                           F::Provenance::IntervalDerived);
        if (derived.hasCourse)
            fields.course = F::Field<double>::available(derived.course.value(),
                                                       F::Provenance::IntervalDerived);
        if (derived.hasVerticalSpeed) {
            fields.rawVerticalSpeed = F::Field<double>::available(derived.verticalSpeed.value(),
                                                                 F::Provenance::IntervalDerived);
            const bool pressure = derived.altitudeSource == IgcReplayDerivedValues::AltitudeSource::Pressure;
            interval.verticalSpeedBasis = pressure ? F::AltitudeBasis::Barometric : F::AltitudeBasis::Gps;
            interval.verticalSpeedReference = pressure ? pressureReference : gpsReference;
        }
        if (derived.hasGroundSpeed || derived.hasCourse || derived.hasVerticalSpeed) {
            interval.supplied = true;
            interval.startMs = previous->flightTimeMs();
            interval.endMs = sample.flightTimeMs();
        }
    }
    F::Time time;
    time.hasSourceElapsedTime = true;
    time.sourceElapsedTimeMs = sample.flightTimeMs();
    time.hasSourceUtc = sample.hasUtc();
    if (time.hasSourceUtc) time.sourceUtc = sample.utc();
    Result result;
    result.frame = F(source, firstObservationId + quint64(retainedIndex),
        F::Shape::CompleteOwnship, F::Fix(valid ? F::FixState::Valid : F::FixState::Invalid),
        fields, time, continuity, interval);
    if (!result.frame.isValid()) return failure(Error::InvalidFrame);
    return result;
}
