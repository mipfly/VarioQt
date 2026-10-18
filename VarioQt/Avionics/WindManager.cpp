#include "WindManager.h"

#include "Application/VarioQSettings.h"
#include <QDebug>

#include "Wind.h"
#include "Avionics/AircraftManager.h"
#include "Avionics/FlightDataRouter.h"
#include <cmath>

WindManager::WindManager(QObject *parent) : QObject(parent)
{
    VarioQSettings settings;
    wind.setNumAverage(settings.value("WindManager/NumAverage",10).toInt());
    wind.setNumReadings(settings.value("WindManager/NumReadings",200).toInt());
    wind.setDataSpread(settings.value("WindManager/DataSpread",80).toInt());
    wind.setRmsError(settings.value("WindManager/RmsError",3.5).toFloat());

    auto &aircraft = AircraftManager::instance().aircraft;
    auto &router = FlightDataRouter::instance();
    connect(&aircraft, &Aircraft::speedCourseChanged, this,
            [this, &aircraft, &router](Speed speed, Angle course) {
        using F = FlightDataRouter::Field;
        // Read only accepted scalar inputs. Publication is active during this
        // synchronous signal, so do not reject merely because it is active.
        const bool qualified = router.publicationOpen() && !router.transitionPending()
            && router.liveSideEffectsAllowed() && aircraft.legacyFlightOutputsAllowed()
            && router.available(F::Fix) && router.available(F::Course)
            && router.available(F::GroundSpeed) && router.available(F::SpeedCourse)
            && aircraft.available(F::Course) && aircraft.available(F::GroundSpeed)
            && aircraft.available(F::SpeedCourse) && std::isfinite(speed.value())
            && speed.value() >= 0 && std::isfinite(course.toRadians());
        if (qualified) wind.push(speed, course);
        else resetSourceState();
    });
    const auto invalidate = [this](quint64) { resetSourceState(); };
    connect(&router, &FlightDataRouter::sourceResetRequired, this, invalidate, Qt::DirectConnection);
    connect(&router, &FlightDataRouter::sourceStateInvalidated, this, invalidate, Qt::DirectConnection);
    connect(&router, &FlightDataRouter::sourceFieldUnavailable, this, [this](int field) {
        using F = FlightDataRouter::Field;
        const auto f = static_cast<F>(field);
        if (f == F::Fix || f == F::Course || f == F::GroundSpeed || f == F::SpeedCourse)
            resetSourceState();
    }, Qt::DirectConnection);
    connect(&aircraft, &Aircraft::primaryCompatibilityCommitted, this, [this, &aircraft](quint64) {
        if (!aircraft.legacyFlightOutputsAllowed()) resetSourceState();
    }, Qt::DirectConnection);
    connect(&router, &QObject::destroyed, this, [this] { resetSourceState(); });

    connect(&wind,
            &Wind::windDirComputeFinish,
            this,
            &WindManager::windDirComputeFinish);

    connect(&wind,
            &Wind::windSpeedComputeFinish,
            this,
            &WindManager::windSpeedComputeFinish);
}

void WindManager::setNumAverage(int avg)
{
    VarioQSettings settings;
    wind.setNumAverage(avg);
    emit windInvalidated();
    settings.setValue("WindManager/NumAverage",avg);
}

int WindManager::numAverage()
{
    return wind.numAverage();
}

void WindManager::setNumReadings(int read)
{
    VarioQSettings settings;
    wind.setNumReadings(read);
    emit windInvalidated();
    settings.setValue("WindManager/NumReadings",read);
}

int WindManager::numReadings()
{
    return wind.numReadings();
}

void WindManager::setRmsError(float error)
{
    VarioQSettings settings;
    wind.setRmsError(error);
    emit windInvalidated();
    settings.setValue("WindManager/RmsError",error);
}

float WindManager::getRmsError()
{
    return wind.rmsError();
}

void WindManager::setDataSpread(int spread)
{
    VarioQSettings settings;
    wind.setDataSpread(spread);
    emit windInvalidated();
    settings.setValue("WindManager/DataSpread",spread);
}

int WindManager::dataSpread()
{
    return wind.dataSpreed();
}

Angle WindManager::windDir()
{
    return wind.windDir();
}

Speed WindManager::windSpeed()
{
    return wind.windSpeed();
}

bool WindManager::available() const
{
    return AircraftManager::instance().aircraft.legacyFlightOutputsAllowed()
        && (wind.available());
}

void WindManager::resetSourceState()
{
    wind.resetSourceState();
    emit windInvalidated();
}
