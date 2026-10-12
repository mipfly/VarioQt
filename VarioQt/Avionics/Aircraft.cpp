#include "Aircraft.h"

#include <QDebug>
#include <cmath>
#include <limits>

Aircraft::Aircraft(QObject *parent) : QObject(parent)
{

}

Coord Aircraft::coord() const
{
    return mCoord;
}

void Aircraft::setCoord(const Coord &coord)
{
    mCoord = coord;
    mAvailable[static_cast<int>(FlightDataRouter::Field::Coordinate)] = coord.isValid();
    emit coordChanged(mCoord);
}

Speed Aircraft::speed() const
{
    return mSpeed;
}

void Aircraft::setSpeed(const Speed &speed)
{
    mSpeed = speed;
    mAvailable[static_cast<int>(FlightDataRouter::Field::GroundSpeed)] = true;
    emit speedChanged(mSpeed);
}

Angle Aircraft::course() const
{
    return mCourse;
}

void Aircraft::setCourse(const Angle &course)
{
    mCourse = course;
    mAvailable[static_cast<int>(FlightDataRouter::Field::Course)] = true;
    emit courseChanged(mCourse);
}

Height Aircraft::gpsHeight() const
{
    return mGpsHeight;
}

void Aircraft::setGpsHeight(const Height &gpsHeight)
{
    mGpsHeight = gpsHeight;
    mAvailable[static_cast<int>(FlightDataRouter::Field::GpsAltitude)] = true;
    if ((mSourceWasReset && !mMaxGpsHeightAvailable) || mMaxGpsHeight < mGpsHeight) mMaxGpsHeight = mGpsHeight;
    mMaxGpsHeightAvailable = true;
    emit gpsHeightChanged(mGpsHeight);
}

Height Aircraft::mslHeight() const
{
    return mMslHeight;
}

void Aircraft::setMslHeight(const Height &mslHeight)
{
    mMslHeight = mslHeight;
    mAvailable[static_cast<int>(FlightDataRouter::Field::BarometricAltitude)] = true;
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
    //qDebug()<<"vhVar="<<airSpeed.vhVar()<<"\tVspped="<<mVerticalSpeed.value() * 100;
    mVerticalSpeed = verticalSpeed - Speed(airSpeed.vhVar()/100.0);
    mAvailable[static_cast<int>(FlightDataRouter::Field::VerticalSpeed)] = true;
    //mVerticalSpeed = verticalSpeed;
    emit verticalSpeedChanged(mVerticalSpeed);
    int cmps = static_cast<int>(mVerticalSpeed.value() * 100);
    emit cmpsChanged(cmps);
}

void Aircraft::doTakeoff()
{
    mMaxGpsHeight = mGpsHeight;
    mTakeoffCoord = mCoord;
    mTakeoffTime = QTime::currentTime();
    mTakeoffHeight = mGpsHeight;
    mTakeoffCoordAvailable = available(FlightDataRouter::Field::Coordinate) && mCoord.isValid();
    mTakeoffHeightAvailable = available(FlightDataRouter::Field::GpsAltitude);
    mTakeoffMetadataAvailable = true;
}

void Aircraft::doLand()
{
    mLandTime = QTime::currentTime();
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
    return mPrimaryRouter->frameState().lastCommit.commitId != 0;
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
    // No public setters, filters, extrema or signals during installation.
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
    // Effective/TEC vario and physical outputs remain unsupported. Raw vario,
    // pressure, HDOP and geoid are readable only through the qualified raw state.
    mVerticalSpeed = Speed();
    airSpeed.invalidateOutputs();
    mMaxGpsHeightAvailable = mTakeoffMetadataAvailable = mLandingMetadataAvailable = false;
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
