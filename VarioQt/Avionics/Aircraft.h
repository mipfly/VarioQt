#ifndef AIRCRAFT_H
#define AIRCRAFT_H

#include <QObject>
#include "FlightDataRouter.h"
#include <QTime>

#include "NavigationUtils/Coord.h"
#include "UnitsUtils/Speed.h"
#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Distance.h"
#include "UnitsUtils/Height.h"
#include "Avionics/AirSpeed.h"

class Aircraft : public QObject
{
    Q_OBJECT
public:
    explicit Aircraft(QObject *parent = nullptr);
    Coord coord() const;
    Speed speed() const;
    Angle course() const;
    Height gpsHeight() const;
    Height mslHeight() const;
    Speed tas() const;
    Speed verticalSpeed() const;
    Coord takeoffCoord() const;
    QTime takeoffTime() const;

    QTime landTime() const;

    Height takeoffHeight() const;
    AirSpeed airSpeed;
    Height maxGpsHeight() const;
    bool sourceStateWasReset() const { return mSourceWasReset; }
    void resetSourceState(); // silent: no measurement/event signals
    void invalidateSourceField(int field);
    bool available(FlightDataRouter::Field field) const;
    bool maxGpsHeightAvailable() const { return mMaxGpsHeightAvailable && flightProcessingAllowed(); }
    bool takeoffMetadataAvailable() const { return mTakeoffMetadataAvailable; }
    bool takeoffCoordAvailable() const { return mTakeoffCoordAvailable; }
    bool takeoffHeightAvailable() const { return mTakeoffHeightAvailable; }
    bool landingMetadataAvailable() const { return mLandingMetadataAvailable; }
    bool bindPrimaryCompatibility(FlightDataRouter &router);
    bool usingTypedCompatibility() const { return mCompatibilityAuthority == CompatibilityAuthority::Typed; }
    bool legacyFlightOutputsAllowed() const;
    bool flightProcessingAllowed() const;
    FlightDataRouter *flightDataRouter() const { return mPrimaryRouter.data(); }
    // For consumers of primaryCompatibilityCommitted: includes explicit
    // unavailability, excludes carried fields. Metadata lives in FrameState.
    bool primaryObservationChanged(FlightDataRouter::Field field) const;
    // Raw metadata remains router-owned. Invalid/unknown fix can retain
    // diagnostic measurements here, without qualifying legacy navigation.
    FlightDataRouter::FrameState primaryCompatibilityState() const;
    bool gpsMslHeightAvailable() const;

private:
    void processPrimaryObservation(const FlightDataRouter::Delivery &observation, bool compensateVario);
    void applyPrimaryCompatibility(const FlightDataRouter::FrameState &state);
    bool primaryCompatibilityCurrent() const;
    QPointer<FlightDataRouter> mPrimaryRouter;
    enum class CompatibilityAuthority { ScalarLive, Typed, Retired };
    CompatibilityAuthority mCompatibilityAuthority = CompatibilityAuthority::ScalarLive;
    bool mSourceWasReset = false;
    bool mAvailable[12] = {};
    bool mMaxGpsHeightAvailable = false;
    bool mTakeoffMetadataAvailable = false;
    bool mTakeoffCoordAvailable = false;
    bool mTakeoffHeightAvailable = false;
    bool mLandingMetadataAvailable = false;
    Coord mCoord;
    Coord mTakeoffCoord;
    Speed mSpeed;
    Speed mVerticalSpeed;
    Angle mCourse;
    Height mGpsHeight;
    Height mMaxGpsHeight;
    Height mMslHeight;
    Height mTakeoffHeight;
    QTime mTakeoffTime;
    QTime mLandTime;

signals:
    // Atomic selected-source notification. Field stamps distinguish new data
    // from carry; legacy measurement/effect signals stay silent for typed input.
    void primaryCompatibilityCommitted(quint64 commitId);
    void coordChanged(Coord coord);
    void speedChanged(Speed speed);
    void verticalSpeedChanged(Speed speed);
    void cmpsChanged(int cmps);
    void courseChanged(Angle course);
    void gpsHeightChanged(Height gpsHeight);
    void mslHeightChanged(Height mslHeight);
    void tasChanged(Speed tas);
    void speedCourseChanged(Speed speed, Angle course);

public slots:
    void setCoord(const Coord &coord);
    void setSpeed(const Speed &speed);
    void setCourse(const Angle &course);
    void setGpsHeight(const Height &gpsHeight);
    void setMslHeight(const Height &mslHeight);
    void setVerticalSpeed(const Speed &verticalSpeed);
    void setSpeedCourse(Speed speed, Angle course);
    void doTakeoff();
    void doLand();
};

#endif // AIRCRAFT_H
