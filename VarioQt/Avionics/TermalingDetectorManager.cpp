/*
VarioQt
Copyright (C) 2019  SC TechSwarm SRL

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <QDebug>
#include <cmath>
#include "TermalingDetectorManager.h"
#include "Application/VarioQSettings.h"
#include "AircraftManager.h"
#include "VarioAverageManager.h"

TermalingDetectorManager::TermalingDetectorManager(QObject *parent) : QObject(parent)
{
    VarioQSettings settings;
    _termalingActiveDetectEnable = settings.value("termaling/termalActiveDetect",true).toBool();
    mTurnIntegralSaturation = settings.value("termaling/turnIntegralSaturation",150).toInt();
    mTurnIntegralDecay = settings.value("termaling/turnIntegralDecay",1).toFloat();
    mActiveateTreshold = settings.value("termaling/activateTreshold",80).toInt();
    mDeactivateTreshold = settings.value("termaling/deactivateTreshold",60).toInt();
}

int TermalingDetectorManager::turnIntegralSaturation() const
{
    return mTurnIntegralSaturation;
}

void TermalingDetectorManager::setTurnIntegralSaturation(int turnIntegralSaturation)
{
    mTurnIntegralSaturation = turnIntegralSaturation;
    VarioQSettings settings;
    settings.setValue("termaling/turnIntegralSaturation",turnIntegralSaturation);
}

float TermalingDetectorManager::turnIntegralDecay() const
{
    return mTurnIntegralDecay;
}

void TermalingDetectorManager::setTurnIntegralDecay(float turnIntegralDecay)
{
    mTurnIntegralDecay = turnIntegralDecay;
    VarioQSettings settings;
    settings.setValue("termaling/turnIntegralDecay",turnIntegralDecay);
}

int TermalingDetectorManager::activeateTreshold() const
{
    return mActiveateTreshold;
}

void TermalingDetectorManager::setActiveateTreshold(int activeateTreshold)
{
    mActiveateTreshold = activeateTreshold;
    VarioQSettings settings;
    settings.setValue("termaling/activateTreshold",activeateTreshold);
}

int TermalingDetectorManager::deactivateTreshold() const
{
    return mDeactivateTreshold;
}

void TermalingDetectorManager::setDeactivateTreshold(int deactivateTreshold)
{
    mDeactivateTreshold = deactivateTreshold;
    VarioQSettings settings;
    settings.setValue("termaling/deactivateTreshold",deactivateTreshold);
}

bool TermalingDetectorManager::termalingActiveDetectEnable() const
{
    return _termalingActiveDetectEnable;
}

void TermalingDetectorManager::setTermalingActiveDetectEnable(bool termalingActiveDetectEnable)
{
    // Both transitions start clean, without a stop signal that would page the UI.
    if (_termalingActiveDetectEnable != termalingActiveDetectEnable) resetSourceState();
    _termalingActiveDetectEnable = termalingActiveDetectEnable;
    VarioQSettings settings;
    settings.setValue("termaling/termalActiveDetect",termalingActiveDetectEnable);
}

void TermalingDetectorManager::doHeadingPush(Angle heading)
{
    if(!_termalingActiveDetectEnable)return;
    const Aircraft &aircraft = AircraftManager::instance().aircraft;
    if (!aircraft.available(FlightDataRouter::Field::GroundSpeed)
            || !VarioAverageManager::instance().available()) return;
    if (!mHeadingAvailable) {
        mLastCourse = heading.toDegrees(); mHeadingAvailable = true; return;
    }
    const float course = heading.toDegrees();
    // Keep fractional turns and wrap at North before rejecting large jumps.
    const float diff = std::fabs(std::remainder(course - mLastCourse, 360.0f));
    mLastCourse = course;
    if(diff<90)
    {
        mAbsTurnIntegral+=diff;
    }
    if(mAbsTurnIntegral > mTurnIntegralSaturation)mAbsTurnIntegral = mTurnIntegralSaturation;
    if(mAbsTurnIntegral > mTurnIntegralDecay)mAbsTurnIntegral-=mTurnIntegralDecay;

    if(!mTermalingActive
            && mAbsTurnIntegral>mActiveateTreshold
            && VarioAverageManager::instance().average().value()>-0.3
            && AircraftManager::instance().aircraft.speed().toKilometersPerHour()>10)
    {
        mTermalingActive = true;
        emit termalingStart();
    }
    if(mTermalingActive && mAbsTurnIntegral<mDeactivateTreshold)
    {
        mTermalingActive = false;
        emit termalingStop();
    }
}

void TermalingDetectorManager::resetSourceState()
{
    mLastCourse = 0; mHeadingAvailable = false;
    mAbsTurnIntegral = 0; mTermalingActive = false;
    emit automaticPageStateInvalidated();
}
