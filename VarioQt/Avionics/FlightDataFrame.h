#ifndef FLIGHTDATAFRAME_H
#define FLIGHTDATAFRAME_H

#include "FlightAcquisition.h"
#include <QDateTime>

// One observation/update, never a snapshot of carried latest state. There are
// deliberately no production publishers or router connections in this phase.
class FlightDataFrame
{
public:
    enum class Shape { Partial, CompleteOwnship };
    enum class FieldState { NotSupplied, Unavailable, Available };
    enum class FixState { Unknown, Valid, Invalid };
    enum class Provenance { None, LiveSensor, Recorded, IntervalDerived };
    enum class AltitudeReference {
        Unknown, DeviceReportedMsl, GnssEllipsoid, IsaPressure
    };
    enum class Continuity { Unspecified, NoPredecessor, Continuous, Break };
    enum class AltitudeBasis { None, Gps, Barometric };

    // This small template gives all fields the same absence semantics. A value
    // can only be read through a non-null pointer when its tag is Available.
    template<class T> class Field {
    public:
        Field() : mState(FieldState::NotSupplied), mProvenance(Provenance::None), mValue() {}
        static Field unavailable() {
            return Field(FieldState::Unavailable, Provenance::None, T());
        }
        static Field available(const T &value, Provenance provenance) {
            return Field(FieldState::Available, provenance, value);
        }
        FieldState state() const { return mState; }
        Provenance provenance() const { return mProvenance; }
        const T *value() const { return mState == FieldState::Available ? &mValue : nullptr; }
    private:
        Field(FieldState state, Provenance provenance, const T &value)
            : mState(state), mProvenance(provenance), mValue(value) {}
        FieldState mState;
        Provenance mProvenance;
        T mValue;
    };

    // Position contains geometry only; Coord's legacy metadata is not an input
    // authority. Degrees, metres, m/s, radians and pascals are used below.
    struct Position {
        double latitudeDegrees = 0;
        double longitudeDegrees = 0;
        Position() = default;
        Position(double latitude, double longitude)
            : latitudeDegrees(latitude), longitudeDegrees(longitude) {}
    };
    struct Altitude {
        double meters = 0;
        AltitudeReference reference = AltitudeReference::Unknown;
        Altitude() = default;
        Altitude(double value, AltitudeReference datum)
            : meters(value), reference(datum) {}
    };
    struct Fix {
        bool supplied = false;
        FixState state = FixState::Unknown;
        Fix() = default;
        explicit Fix(FixState value) : supplied(true), state(value) {}
    };
    // Construction inputs are copied. Published access is const only. Complete
    // observations must tag ALL nine fields, plus fix, even when unavailable.
    struct Fields {
        Field<Position> position;
        Field<Altitude> gpsAltitude;
        Field<Altitude> barometricAltitude;
        Field<double> groundSpeed;       // m/s, nonnegative
        Field<double> course;            // radians, [0, 2*pi)
        Field<double> rawVerticalSpeed;  // m/s, signed; never TEC-corrected
        Field<double> hdop;              // dimensionless, nonnegative
        Field<double> geoidSeparation;   // metres, signed
        Field<double> dynamicPressure;   // pascals, nonnegative
    };
    struct Time {
        // Absent members retain their default backing storage. Flags, rather
        // than numeric values, determine presence (including available zero).
        // Optional source timeline milliseconds, not receipt/system time.
        // Producer defines its origin and unwraps rollover before constructing.
        bool hasMeasurementTime = false;
        qint64 measurementTimeMs = 0;
        // Historical elapsed time starts at the retained flight's origin; zero
        // is valid. Required for Replay-origin shapes, including the first point.
        bool hasSourceElapsedTime = false;
        qint64 sourceElapsedTimeMs = 0;
        bool hasSourceUtc = false;
        QDateTime sourceUtc; // if supplied, must be valid and explicitly Qt::UTC
    };
    struct Interval {
        bool supplied = false;
        // When not supplied, all interval members must remain at defaults.
        // Same source timeline as elapsed time for Replay, measurement time for
        // LIVE. All IntervalDerived fields in this observation use this interval.
        qint64 startMs = 0;
        qint64 endMs = 0;
        // Required only for interval-derived vertical speed; independent of the
        // current point's altitude availability. Unknown datum remains honest.
        AltitudeBasis verticalSpeedBasis = AltitudeBasis::None;
        AltitudeReference verticalSpeedReference = AltitudeReference::Unknown;
    };

    // observationId is a nonzero caller ordinal within origin/generation. It
    // distinguishes sentences sharing an ingress receipt and duplicate source
    // timestamps. Uniqueness/admission is a future router responsibility.
    FlightDataFrame(); // Invalid placeholder for Qt5 metatype storage, never an observation.
    FlightDataFrame(const FlightSourceToken &source, quint64 observationId,
                    Shape shape, const Fix &fix, const Fields &fields,
                    const Time &time, Continuity continuity, const Interval &interval);

    const FlightSourceToken &source() const { return mSource; }
    quint64 observationId() const { return mObservationId; }
    Shape shape() const { return mShape; }
    const Fix &fix() const { return mFix; }
    const Fields &fields() const { return mFields; }
    const Time &time() const { return mTime; }
    Continuity continuity() const { return mContinuity; }
    const Interval &interval() const { return mInterval; }
    // Invalid construction is explicit and inert. Future acceptance MUST check
    // this result before any state mutation; no implicit defaults repair input.
    bool isValid() const { return mValidationError.isEmpty(); }
    const QString &validationError() const { return mValidationError; }

private:
    QString validate() const;
    FlightSourceToken mSource;
    quint64 mObservationId;
    Shape mShape;
    Fix mFix;
    Fields mFields;
    Time mTime;
    Continuity mContinuity;
    Interval mInterval;
    QString mValidationError;
};

Q_DECLARE_METATYPE(FlightDataFrame)

#endif
