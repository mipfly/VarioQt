#include "FlightDataFrame.h"
#include <cmath>

namespace {
bool validReference(FlightDataFrame::AltitudeReference reference)
{
    using Reference = FlightDataFrame::AltitudeReference;
    return reference == Reference::Unknown || reference == Reference::DeviceReportedMsl
            || reference == Reference::GnssEllipsoid || reference == Reference::IsaPressure;
}

template<class T> bool validField(const FlightDataFrame::Field<T> &field,
                                FlightSourceOrigin origin, bool complete, bool mayDerive)
{
    using State = FlightDataFrame::FieldState;
    using Provenance = FlightDataFrame::Provenance;
    if (field.state() != State::Available)
        return (field.state() == State::Unavailable
                || (!complete && field.state() == State::NotSupplied))
                && field.provenance() == Provenance::None;
    return (field.provenance() == Provenance::LiveSensor && origin == FlightSourceOrigin::Live)
            || (field.provenance() == Provenance::Recorded && (origin == FlightSourceOrigin::Replay || origin == FlightSourceOrigin::Demo))
            || (field.provenance() == Provenance::IntervalDerived && mayDerive);
}

bool finite(const FlightDataFrame::Field<double> &field)
{
    return !field.value() || std::isfinite(*field.value());
}
bool nonnegative(const FlightDataFrame::Field<double> &field)
{
    return !field.value() || *field.value() >= 0;
}
}

FlightDataFrame::FlightDataFrame()
    : FlightDataFrame(FlightSourceToken(), 0, Shape::Partial, Fix(), Fields(),
                      Time(), Continuity::Unspecified, Interval())
{
}

FlightDataFrame::FlightDataFrame(const FlightSourceToken &source, quint64 observationId,
        Shape shape, const Fix &fix, const Fields &fields, const Time &time,
        Continuity continuity, const Interval &interval)
    : mSource(source), mObservationId(observationId), mShape(shape), mFix(fix),
      mFields(fields), mTime(time), mContinuity(continuity), mInterval(interval),
      mValidationError(validate())
{
}

QString FlightDataFrame::validate() const
{
    if ((mSource.origin != FlightSourceOrigin::Live && mSource.origin != FlightSourceOrigin::Replay
         && mSource.origin != FlightSourceOrigin::Demo)
            || mSource.receivedAtMs < -1 || !mObservationId)
        return QStringLiteral("Invalid source/observation identity");
    if (mShape != Shape::Partial && mShape != Shape::CompleteOwnship)
        return QStringLiteral("Invalid observation shape");
    const bool complete = mShape == Shape::CompleteOwnship;
    if ((mFix.state != FixState::Unknown && mFix.state != FixState::Valid && mFix.state != FixState::Invalid)
            || (!mFix.supplied && (complete || mFix.state != FixState::Unknown)))
        return QStringLiteral("Invalid or unaccounted fix state");
    if (!validField(mFields.position, mSource.origin, complete, false)
            || !validField(mFields.gpsAltitude, mSource.origin, complete, false)
            || !validField(mFields.barometricAltitude, mSource.origin, complete, false)
            || !validField(mFields.groundSpeed, mSource.origin, complete, true)
            || !validField(mFields.course, mSource.origin, complete, true)
            || !validField(mFields.rawVerticalSpeed, mSource.origin, complete, true)
            || !validField(mFields.hdop, mSource.origin, complete, false)
            || !validField(mFields.geoidSeparation, mSource.origin, complete, false)
            || !validField(mFields.dynamicPressure, mSource.origin, complete, false))
        return QStringLiteral("Unaccounted field or incompatible provenance");
    if (const Position *p = mFields.position.value()) {
        if (!std::isfinite(p->latitudeDegrees) || !std::isfinite(p->longitudeDegrees)
                || p->latitudeDegrees < -90 || p->latitudeDegrees > 90
                || p->longitudeDegrees < -180 || p->longitudeDegrees > 180)
            return QStringLiteral("Invalid available position");
    }
    if (const Altitude *a = mFields.gpsAltitude.value()) {
        if (!std::isfinite(a->meters) || !validReference(a->reference)
                || a->reference == AltitudeReference::IsaPressure)
            return QStringLiteral("Invalid GNSS altitude/reference");
    }
    if (const Altitude *a = mFields.barometricAltitude.value()) {
        if (!std::isfinite(a->meters) || !validReference(a->reference)
                || a->reference == AltitudeReference::GnssEllipsoid)
            return QStringLiteral("Invalid barometric altitude/reference");
    }
    if (!finite(mFields.groundSpeed) || !finite(mFields.course) || !finite(mFields.rawVerticalSpeed)
            || !finite(mFields.hdop) || !finite(mFields.geoidSeparation) || !finite(mFields.dynamicPressure)
            || !nonnegative(mFields.groundSpeed) || !nonnegative(mFields.hdop)
            || !nonnegative(mFields.dynamicPressure)
            || (mFields.course.value() && (*mFields.course.value() < 0
                                          || *mFields.course.value() >= 2 * std::acos(-1.0))))
        return QStringLiteral("Invalid available scalar measurement");
    // Unknown/invalid fix can carry a recorded position for diagnostics. It is
    // not proof of navigational usability; the future router owns that decision.
    if ((mTime.hasMeasurementTime && mTime.measurementTimeMs < 0)
            || (!mTime.hasMeasurementTime && mTime.measurementTimeMs != 0)
            || (mTime.hasSourceElapsedTime && mTime.sourceElapsedTimeMs < 0)
            || (!mTime.hasSourceElapsedTime && mTime.sourceElapsedTimeMs != 0)
            || (mSource.origin != FlightSourceOrigin::Live && !mTime.hasSourceElapsedTime)
            || (!mTime.hasSourceUtc && mTime.sourceUtc.isValid())
            || (mTime.hasSourceUtc && (!mTime.sourceUtc.isValid() || mTime.sourceUtc.timeSpec() != Qt::UTC)))
        return QStringLiteral("Invalid or missing source time");
    if (mContinuity != Continuity::Unspecified && mContinuity != Continuity::NoPredecessor
            && mContinuity != Continuity::Continuous && mContinuity != Continuity::Break)
        return QStringLiteral("Invalid continuity");
    const bool derivedVertical = mFields.rawVerticalSpeed.provenance() == Provenance::IntervalDerived;
    const bool derived = derivedVertical || mFields.groundSpeed.provenance() == Provenance::IntervalDerived
            || mFields.course.provenance() == Provenance::IntervalDerived;
    if (derived != mInterval.supplied)
        return QStringLiteral("Derivative interval must accompany derived values only");
    if (!mInterval.supplied && (mInterval.startMs != 0 || mInterval.endMs != 0))
        return QStringLiteral("Unexpected unsupplied interval endpoints");
    if (mInterval.supplied) {
        const bool historical = mSource.origin != FlightSourceOrigin::Live;
        if (mContinuity != Continuity::Continuous || mInterval.startMs < 0
                || mInterval.endMs <= mInterval.startMs
                || (!historical && !mTime.hasMeasurementTime)
                || mInterval.endMs != (historical ? mTime.sourceElapsedTimeMs : mTime.measurementTimeMs))
            return QStringLiteral("Invalid derivative source interval");
    }
    if (derivedVertical) {
        if ((mInterval.verticalSpeedBasis != AltitudeBasis::Gps
             && mInterval.verticalSpeedBasis != AltitudeBasis::Barometric)
                || !validReference(mInterval.verticalSpeedReference)
                || (mInterval.verticalSpeedBasis == AltitudeBasis::Gps
                    && mInterval.verticalSpeedReference == AltitudeReference::IsaPressure)
                || (mInterval.verticalSpeedBasis == AltitudeBasis::Barometric
                    && mInterval.verticalSpeedReference == AltitudeReference::GnssEllipsoid))
            return QStringLiteral("Invalid vertical derivative altitude basis/reference");
    } else if (mInterval.verticalSpeedBasis != AltitudeBasis::None
               || mInterval.verticalSpeedReference != AltitudeReference::Unknown) {
        return QStringLiteral("Unexpected vertical derivative metadata");
    }
    return QString();
}
