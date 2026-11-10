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

    // Source qualification and reset binding belong to AircraftManager's
    // existing scalar/typed entry. Keep the estimator and publication API.
    connect(&wind, &Wind::windDirComputeFinish, this, [this](Angle dir) {
        if (available()) emit windDirComputeFinish(dir);
    });
    connect(&wind, &Wind::windSpeedComputeFinish, this, [this](Speed speed) {
        if (available()) emit windSpeedComputeFinish(speed);
    });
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
    return AircraftManager::instance().aircraft.flightProcessingAllowed()
        && (wind.available());
}

void WindManager::resetSourceState()
{
    mLastObservationMs = -1;
    wind.resetSourceState();
    emit windInvalidated();
}

void WindManager::pushObservation(Speed speed, Angle course, qint64 timestampMs)
{
    if (timestampMs < 0 || timestampMs < mLastObservationMs
            || !std::isfinite(speed.value()) || speed.value() < 0
            || !std::isfinite(course.toRadians())) return;
    mLastObservationMs = timestampMs;
    wind.push(speed, course);
}
