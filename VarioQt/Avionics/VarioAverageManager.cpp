#include "Avionics/AircraftManager.h"
#include "VarioAverageManager.h"

#include "Application/VarioQSettings.h"

VarioAverageManager::VarioAverageManager(QObject *parent) : QObject(parent)
{
    VarioQSettings settings;
    mAverageSeconds = settings.value("VarioAverageManager/AverageSeconds",30).toInt();
    mVarioAverage.setAverageSeconds(mAverageSeconds);
}

void VarioAverageManager::setAverageSeconds(int seconds)
{
    mAverageSeconds = seconds;
    VarioQSettings settings;
    settings.setValue("VarioAverageManager/AverageSeconds",mAverageSeconds);
    mVarioAverage.setAverageSeconds(mAverageSeconds);
}

int VarioAverageManager::averageSeconds()
{
    return mAverageSeconds;
}

Speed VarioAverageManager::averageMax() const
{
    return mAverageMax;
}

Speed VarioAverageManager::average()
{
    return mVarioAverage.getAverageSpeed();
}

Speed VarioAverageManager::averageMin() const
{
    return mAverageMin;
}

void VarioAverageManager::resetMinMax()
{
    mAverageMax = 0;
    mAverageMin = 0;
}

void VarioAverageManager::pushValue(Speed speed)
{
    mVarioAverage.pushValue(speed);
    if(!mVarioAverage.isDataValid())return;
    mExtremaAvailable = true;
    Speed avgSpeed = mVarioAverage.getAverageSpeed();
    if(avgSpeed>mAverageMax)
    {
        mAverageMax = avgSpeed;
        emit averageMaxChanged(mAverageMax);
    }
    if(avgSpeed<mAverageMin)
    {
        mAverageMin = avgSpeed;
        emit averageMinChanged(mAverageMin);
    }
}

Speed VarioAverageManager::averageClimb()
{
    return mVarioAverage.averageClimb();
}

Speed VarioAverageManager::averageSink()
{
    return mVarioAverage.averageSink();
}

void VarioAverageManager::resetSourceState()
{
    mVarioAverage.resetSourceState();
    mAverageMax = Speed(); mAverageMin = Speed(); mExtremaAvailable = false;
}

bool VarioAverageManager::available()
{
    return AircraftManager::instance().aircraft.legacyFlightOutputsAllowed()
        && (mVarioAverage.isDataValid());
}

bool VarioAverageManager::extremaAvailable() const
{
    return AircraftManager::instance().aircraft.legacyFlightOutputsAllowed()
        && (mExtremaAvailable);
}

bool VarioAverageManager::climbAvailable() const
{
    return AircraftManager::instance().aircraft.legacyFlightOutputsAllowed()
        && (mVarioAverage.climbAvailable());
}

bool VarioAverageManager::sinkAvailable() const
{
    return AircraftManager::instance().aircraft.legacyFlightOutputsAllowed()
        && (mVarioAverage.sinkAvailable());
}
