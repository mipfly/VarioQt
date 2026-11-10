#include "Avionics/AircraftManager.h"
#include "GlideManager.h"

#include "Application/VarioQSettings.h"

GlideManager::GlideManager(QObject *parent) : QObject(parent)
{
    VarioQSettings settings;
    mAverageSeconds = settings.value("GlideManager/AverageSeconds",10).toInt();
    mGlide.setAverageSeconds(mAverageSeconds);
    connect(&mGlide,&Glide::glideChanged,this,&GlideManager::glideChanged);
}

int GlideManager::averageSeconds() const
{
    return mAverageSeconds;
}

void GlideManager::setAverageSeconds(int averageSeconds)
{
    mAverageSeconds = averageSeconds;
    mGlide.setAverageSeconds(averageSeconds);
    VarioQSettings settings;
    settings.setValue("GlideManager/AverageSeconds",averageSeconds);
}

float GlideManager::glide()
{
    return mGlide.value();
}

void GlideManager::setSpeed(Speed speed)
{
    mGlide.setSpeed(speed);
}

void GlideManager::setVerticalSpeed(Speed speed)
{
    mGlide.setVerticalSpeed(speed);
}

bool GlideManager::available() const
{
    return (AircraftManager::instance().aircraft.legacyFlightOutputsAllowed()
        || (mGlide.temporalActive() && AircraftManager::instance().aircraft.flightProcessingAllowed()))
        && (mGlide.available());
}
