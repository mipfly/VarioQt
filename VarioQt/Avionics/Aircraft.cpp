#include "Aircraft.h"

#include <QDebug>
#include <cmath>
#include <limits>
#ifdef VARIOQT_DESKTOP
#include "Desktop/DesktopSimClock.h"
#endif

namespace {
quint64 primaryFieldCommit(const FlightDataRouter::FrameState &state, FlightDataRouter::Field field)
{
    quint64 commit = 0;
    using F = FlightDataRouter::Field;
    switch (field) {
    case F::Coordinate: commit = state.position.stamp.commitId; break;
    case F::Fix: commit = state.fixStamp.commitId; break;
    case F::GroundSpeed: commit = state.groundSpeed.stamp.commitId; break;
    case F::Course: commit = state.course.stamp.commitId; break;
    case F::GpsAltitude: commit = state.gpsAltitude.stamp.commitId; break;
    case F::BarometricAltitude: commit = state.barometricAltitude.stamp.commitId; break;
    case F::VerticalSpeed: commit = state.rawVerticalSpeed.stamp.commitId; break;
    default: return 0;
    }
    return commit;
}
}

Aircraft::Aircraft(QObject *parent) : QObject(parent)
{

}

Coord Aircraft::coord() const
{
    return mCoord;
}

void Aircraft::setCoord(const Coord &coord)
{
    FlightDataRouter::Delivery observation;
    observation.field = FlightDataRouter::Field::Coordinate; observation.coordinate = coord;
    processPrimaryObservation(observation, false);
    emit coordChanged(mCoord);
}

Speed Aircraft::speed() const
{
    return mSpeed;
}

void Aircraft::setSpeed(const Speed &speed)
{
    FlightDataRouter::Delivery observation;
    observation.field = FlightDataRouter::Field::GroundSpeed; observation.speed = speed;
    processPrimaryObservation(observation, false);
    emit speedChanged(mSpeed);
}

Angle Aircraft::course() const
{
    return mCourse;
}

void Aircraft::setCourse(const Angle &course)
{
    FlightDataRouter::Delivery observation;
    observation.field = FlightDataRouter::Field::Course; observation.course = course;
    processPrimaryObservation(observation, false);
    emit courseChanged(mCourse);
}

Height Aircraft::gpsHeight() const
{
    return mGpsHeight;
}

void Aircraft::setGpsHeight(const Height &gpsHeight)
{
    FlightDataRouter::Delivery observation;
    observation.field = FlightDataRouter::Field::GpsAltitude; observation.height = gpsHeight;
    processPrimaryObservation(observation, false);
    emit gpsHeightChanged(mGpsHeight);
}

Height Aircraft::mslHeight() const
{
    return mMslHeight;
}

void Aircraft::setMslHeight(const Height &mslHeight)
{
    FlightDataRouter::Delivery observation;
    observation.field = FlightDataRouter::Field::BarometricAltitude; observation.height = mslHeight;
    processPrimaryObservation(observation, false);
    emit mslHeightChanged(mMslHeight);
}

Speed Aircraft::verticalSpeed() const
{
    return mVerticalSpeed;
}

Coord Aircraft::takeoffCoord() const
{
    return mTakeoffCoord;
}

QTime Aircraft::takeoffTime() const
{
    return mTakeoffTime;
}

QTime Aircraft::landTime() const
{
    return mLandTime;
}

Height Aircraft::takeoffHeight() const
{
    return mTakeoffHeight;
}

Height Aircraft::maxGpsHeight() const
{
    return mMaxGpsHeight;
}

void Aircraft::setVerticalSpeed(const Speed &verticalSpeed)
{
    FlightDataRouter::Delivery observation;
    observation.field = FlightDataRouter::Field::VerticalSpeed; observation.speed = verticalSpeed;
    processPrimaryObservation(observation, true);
    emit verticalSpeedChanged(mVerticalSpeed);
    int cmps = static_cast<int>(mVerticalSpeed.value() * 100);
    emit cmpsChanged(cmps);
}

// Shared numerical entry. Publication and physical/persistent effects belong
// to the caller: scalar LIVE retains its signals; typed commits stay atomic.
void Aircraft::processPrimaryObservation(const FlightDataRouter::Delivery &observation, bool compensateVario)
{
    using F = FlightDataRouter::Field;
    switch (observation.field) {
    case F::Coordinate: mCoord = observation.coordinate; break;
    case F::GroundSpeed: mSpeed = observation.speed; break;
    case F::Course: mCourse = observation.course; break;
    case F::GpsAltitude:
        mGpsHeight = observation.height;
        if ((mSourceWasReset && !mMaxGpsHeightAvailable) || mMaxGpsHeight < mGpsHeight)
            mMaxGpsHeight = mGpsHeight;
        mMaxGpsHeightAvailable = true;
        break;
    case F::BarometricAltitude: mMslHeight = observation.height; break;
    case F::VerticalSpeed:
        if (compensateVario) mVerticalSpeed = observation.speed - Speed(airSpeed.vhVar()/100.0);
        else mVerticalSpeed = observation.speed;
        break;
    default: return;
    }
    mAvailable[int(observation.field)] = observation.field != F::Coordinate || mCoord.isValid();
}

void Aircraft::doTakeoff()
{
    mMaxGpsHeight = mGpsHeight;
    mTakeoffCoord = mCoord;
    mTakeoffTime = QTime::currentTime();
#ifdef VARIOQT_DESKTOP
    if (DesktopSimClock::instance().isActive())
        mTakeoffTime = DesktopSimClock::instance().currentLocalTime();
#endif
    mTakeoffHeight = mGpsHeight;
    mTakeoffCoordAvailable = available(FlightDataRouter::Field::Coordinate) && mCoord.isValid();
    mTakeoffHeightAvailable = available(FlightDataRouter::Field::GpsAltitude);
    mTakeoffMetadataAvailable = true;
}

void Aircraft::doLand()
{
    mLandTime = QTime::currentTime();
#ifdef VARIOQT_DESKTOP
    if (DesktopSimClock::instance().isActive())
        mLandTime = DesktopSimClock::instance().currentLocalTime();
#endif
    mLandingMetadataAvailable = true;
}

void Aircraft::resetSourceState()
{
    if (mCompatibilityAuthority != CompatibilityAuthority::ScalarLive)
        mCompatibilityAuthority = CompatibilityAuthority::Retired;
    mSourceWasReset = true;
    for (bool &value : mAvailable) value = false;
    mCoord = Coord(); mTakeoffCoord = Coord();
    mSpeed = Speed(); mVerticalSpeed = Speed(); mCourse = Angle();
    mGpsHeight = Height(); mMslHeight = Height(); mMaxGpsHeight = Height();
    mTakeoffHeight = Height(); mTakeoffTime = QTime(); mLandTime = QTime();
    mMaxGpsHeightAvailable = mTakeoffMetadataAvailable = mLandingMetadataAvailable = false;
    mTakeoffCoordAvailable = mTakeoffHeightAvailable = false;
    airSpeed.resetSourceState();
}

bool Aircraft::available(FlightDataRouter::Field field) const
{
    if (mPrimaryRouter && (!mPrimaryRouter->onOwnerThread() || !mPrimaryRouter->publicationOpen())) return false;
    if (usingTypedCompatibility() ? !primaryCompatibilityCurrent() : !legacyFlightOutputsAllowed()) return false;
    const int i = static_cast<int>(field);
    return i >= 0 && i < 12 && mAvailable[i];
}

bool Aircraft::bindPrimaryCompatibility(FlightDataRouter &router)
{
    if (mPrimaryRouter || thread() != router.thread()) return false;
    const QPointer<Aircraft> model(this);
    if (!router.bindPrimaryCompatibility(this, [model](const FlightDataRouter::FrameState &state) {
            if (model) model->applyPrimaryCompatibility(state);
        }, [model] {
            if (model && model->mCompatibilityAuthority != CompatibilityAuthority::ScalarLive) {
                model->mCompatibilityAuthority = CompatibilityAuthority::ScalarLive;
                // Retire every typed field before the first scalar receiver.
                // Keep numerical filters/extrema; only subsequent scalar setters
                // can qualify their own fields. Engage existing partial-data views.
                model->mSourceWasReset = true;
                for (bool &value : model->mAvailable) value = false;
                model->mCoord = Coord(); model->mSpeed = Speed();
                model->mCourse = Angle(); model->mGpsHeight = Height();
                model->mMslHeight = Height(); model->mVerticalSpeed = Speed();
                return true;
            }
            return false;
        })) return false;
    mPrimaryRouter = &router;
    mCompatibilityAuthority = CompatibilityAuthority::ScalarLive; // new binding has no typed commit
    connect(&router, &FlightDataRouter::sourceResetRequired, this,
            [this](quint64) { resetSourceState(); }, Qt::DirectConnection);
    connect(&router, &QObject::destroyed, this, [this] {
        resetSourceState();
        mCompatibilityAuthority = CompatibilityAuthority::Retired; // fail closed after router retirement
    }, Qt::DirectConnection);
    return true;
}

bool Aircraft::legacyFlightOutputsAllowed() const
{
    if (mCompatibilityAuthority != CompatibilityAuthority::ScalarLive) return false;
    return !mPrimaryRouter || mPrimaryRouter->liveSideEffectsAllowed();
}

bool Aircraft::primaryCompatibilityCurrent() const
{
    if (!usingTypedCompatibility() || !mPrimaryRouter || !mPrimaryRouter->onOwnerThread()
            || !mPrimaryRouter->publicationOpen()) return false;
    const auto stamp = mPrimaryRouter->frameState().lastCommit;
    return stamp.commitId != 0 && mPrimaryRouter->flightProcessingAllowed(stamp.source);
}

bool Aircraft::flightProcessingAllowed() const
{
    return usingTypedCompatibility() ? primaryCompatibilityCurrent() : legacyFlightOutputsAllowed();
}

bool Aircraft::primaryObservationChanged(FlightDataRouter::Field field) const
{
    if (!primaryCompatibilityCurrent()) return false;
    const auto state = mPrimaryRouter->frameState();
    return primaryFieldCommit(state, field) == state.lastCommit.commitId;
}

FlightDataRouter::FrameState Aircraft::primaryCompatibilityState() const
{
    return primaryCompatibilityCurrent() ? mPrimaryRouter->frameState() : FlightDataRouter::FrameState();
}

bool Aircraft::gpsMslHeightAvailable() const
{
    if (!available(FlightDataRouter::Field::GpsAltitude)) return false;
    if (!usingTypedCompatibility()) return true; // preserve the existing LIVE datum assumption
    const auto state = primaryCompatibilityState();
    const auto *altitude = state.gpsAltitude.data.value();
    return altitude && altitude->reference == FlightDataFrame::AltitudeReference::DeviceReportedMsl;
}

void Aircraft::applyPrimaryCompatibility(const FlightDataRouter::FrameState &state)
{
    using F = FlightDataRouter::Field;
    using Datum = FlightDataFrame::AltitudeReference;
    // Legacy units store floats; raw finite doubles remain available in the
    // router even when conversion cannot be represented by a legacy getter.
    const auto representable = [](double value) {
        return std::isfinite(value) && std::abs(value) <= std::numeric_limits<float>::max();
    };
    const auto speedRepresentable = [&representable](double value) {
        if (!representable(value)) return false;
        Speed converted(value);
        return std::isfinite(converted.toFeetsPerMinute()); // largest legacy speed scale
    };
    const auto heightRepresentable = [&representable](double value) {
        if (!representable(value)) return false;
        const Height converted(Distance::fromMeters(value));
        return std::isfinite(converted.toFeets());
    };
    const bool fix = state.fix.supplied && state.fix.state == FlightDataFrame::FixState::Valid;
    const auto *position = state.position.data.value();
    const auto *gps = state.gpsAltitude.data.value();
    const auto *baro = state.barometricAltitude.data.value();
    const auto *speed = state.groundSpeed.data.value();
    const auto *course = state.course.data.value();
    // No public setters or signals during installation. Carried values may be
    // projected again after fix recovery, but never re-enter calculations.
    for (bool &value : mAvailable) value = false;
    mCoord = Coord();
    if (position && fix) { mCoord.setLat(position->latitudeDegrees); mCoord.setLon(position->longitudeDegrees); }
    mAvailable[int(F::Coordinate)] = fix && position;
    mAvailable[int(F::Fix)] = fix;
    mAvailable[int(F::GroundSpeed)] = fix && speed && speedRepresentable(*speed);
    mAvailable[int(F::Course)] = fix && course && representable(*course);
    mAvailable[int(F::GpsAltitude)] = fix && gps && heightRepresentable(gps->meters);
    // mslHeight is explicitly MSL; ISA pressure/unknown altitude never becomes
    // MSL merely to satisfy that legacy getter. Raw altitude is still stamped.
    mAvailable[int(F::BarometricAltitude)] = baro && baro->reference == Datum::DeviceReportedMsl
        && heightRepresentable(baro->meters);
    mSpeed = mAvailable[int(F::GroundSpeed)] ? Speed(*speed) : Speed();
    mCourse = mAvailable[int(F::Course)] ? Angle::fromRadians(*course) : Angle();
    mGpsHeight = mAvailable[int(F::GpsAltitude)] ? Height(Distance::fromMeters(gps->meters)) : Height();
    mMslHeight = mAvailable[int(F::BarometricAltitude)] ? Height(Distance::fromMeters(baro->meters)) : Height();
    // Typed input exposes raw vario, never stale LIVE TEC/TAS. Its provenance
    // and interval remain available in the router-owned observation stamp.
    const bool demo = state.lastCommit.source.origin == FlightSourceOrigin::Demo;
    const auto *vario = state.rawVerticalSpeed.data.value();
    mAvailable[int(F::VerticalSpeed)] = vario && speedRepresentable(*vario);
    mAvailable[int(F::SpeedCourse)] = mAvailable[int(F::GroundSpeed)] && mAvailable[int(F::Course)];
    mVerticalSpeed = mAvailable[int(F::VerticalSpeed)] ? Speed(*vario) : Speed();
    airSpeed.invalidateOutputs();
    // DEMO retains its existing read-only projection. LIVE and REPLAY enter
    // the same primary calculation routines, once per newly stamped field.
    if (!demo) {
        if (state.lastCommit.source.origin == FlightSourceOrigin::Replay && !usingTypedCompatibility()) {
            mMaxGpsHeight = Height(); mMaxGpsHeightAvailable = false;
        }
        for (F field : {F::Coordinate, F::GroundSpeed, F::Course, F::GpsAltitude,
                       F::BarometricAltitude, F::VerticalSpeed}) {
            if (primaryFieldCommit(state, field) != state.lastCommit.commitId || !mAvailable[int(field)]) continue;
            FlightDataRouter::Delivery observation;
            observation.field = field; observation.coordinate = mCoord;
            observation.speed = field == F::VerticalSpeed ? Speed(*vario) : mSpeed;
            observation.course = mCourse;
            observation.height = field == F::GpsAltitude ? mGpsHeight : mMslHeight;
            processPrimaryObservation(observation, false);
        }
    } else mMaxGpsHeightAvailable = false;
    mTakeoffMetadataAvailable = mLandingMetadataAvailable = false;
    mTakeoffCoordAvailable = mTakeoffHeightAvailable = false;
    mCompatibilityAuthority = CompatibilityAuthority::Typed;
    emit primaryCompatibilityCommitted(state.lastCommit.commitId);
    // A direct receiver can delete this model/router/session; no member reads.
}

void Aircraft::invalidateSourceField(int field)
{
    if (field < 0 || field >= 12) return;
    mAvailable[field] = false;
    using F = FlightDataRouter::Field;
    if (field == int(F::GroundSpeed) || field == int(F::Course))
        mAvailable[int(F::SpeedCourse)] = false;
    if (field == int(F::Fix)) {
        for (F f : {F::Coordinate, F::GroundSpeed, F::Course, F::GpsAltitude, F::SpeedCourse})
            mAvailable[int(f)] = false;
    }
    // Retain numeric LIVE values on ordinary fix loss: baseline landing uses
    // the last stopped speed. Only a source transition discards the storage.
}

void Aircraft::setSpeedCourse(Speed speed, Angle course)
{
    mAvailable[int(FlightDataRouter::Field::SpeedCourse)] = true;
    emit speedCourseChanged(speed, course);
}
