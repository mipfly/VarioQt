#include "TakeoffDetect.h"
#include "AircraftManager.h"
#include "Hardware/TimeManager.h"

TakeoffDetect::TakeoffDetect(QObject *parent) : QObject(parent)
{
    connect(&m1SecondTimer,&QTimer::timeout,this,&TakeoffDetect::timerTick);
    m1SecondTimer.start(1000);
}

bool TakeoffDetect::flying() const
{
    return mFlying;
}

void TakeoffDetect::timerTick()
{
    if(!TimeManager::instance().dateTimeSet())return;
    Speed speed = AircraftManager::instance().aircraft.speed();
    Speed vSpeed = AircraftManager::instance().aircraft.verticalSpeed();
    if(mFlying)
    {
        if (speed.toKilometersPerHour() < 3.0 && qAbs(vSpeed.value()) < 0.5) {
            mCount++;
            if (mCount == mLandLimit) {
                // Glider landed
                mCount = 0;
                mFlying = false;
                emit landed();
            }
        }
        else
        {
            mCount = 0;
        }
    }

    if (!mFlying) {
        if (speed.toKilometersPerHour() > 10.0 && true) {
            mCount++;
            if (mCount >= mTakeoffLimit && qAbs(vSpeed.value()) > mVSpeedLimit) {
                mCount = 0;
                mFlying = true;
                emit takeoff();
                /*
                VarioQSettings settings;
                flightId = settings.value("takeOffThread/flightId",0).toInt();
                flightId++;
                if(flightId==1000)flightId=0;
                settings.setValue("takeOffThread/flightId",flightId);
                */
            }
        }
        else
        {
            mCount = 0;
        }
    }
}
