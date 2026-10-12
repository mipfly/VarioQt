#include "WindManager.h"

#include "Application/VarioQSettings.h"
#include <QDebug>

#include "Wind.h"
#include "Avionics/AircraftManager.h"

WindManager::WindManager(QObject *parent) : QObject(parent)
{
    VarioQSettings settings;
    wind.setNumAverage(settings.value("WindManager/NumAverage",10).toInt());
    wind.setNumReadings(settings.value("WindManager/NumReadings",200).toInt());
    wind.setDataSpread(settings.value("WindManager/DataSpread",80).toInt());
    wind.setRmsError(settings.value("WindManager/RmsError",3.5).toFloat());

    if(!connect(&AircraftManager::instance().aircraft,
            &Aircraft::speedCourseChanged,
            &wind,
            &Wind::push))qDebug()<<"Error connecting";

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
