#include "TakeoffDetect.h"
#include "AircraftManager.h"
#include "Hardware/TimeManager.h"
#include "Application/VarioQSettings.h"
#include "Nmea/NmeaParserManager.h"

TakeoffDetect::TakeoffDetect(QObject *parent) : QObject(parent)
{
    connect(&m1SecondTimer,&QTimer::timeout,this,&TakeoffDetect::timerTick);
    m1SecondTimer.start(1000);
}

bool TakeoffDetect::flying() const
{
    return mFlying;
}

int TakeoffDetect::flightId() const
{
    return mFlightId;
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
        if (speed.toKilometersPerHour() > 10.0 && NmeaParserManager::instance().gpsDataGood()) {
            mCount++;
            if (mCount >= mTakeoffLimit && qAbs(vSpeed.value()) > mVSpeedLimit) {
                mCount = 0;
                mFlying = true;
                emit takeoff();

                VarioQSettings settings;
                mFlightId = settings.value("takeOffThread/flightId",1).toInt();
                mFlightId++;
                if(mFlightId==1000)mFlightId=1;
                settings.setValue("takeOffThread/flightId",mFlightId);

            }
        }
        else
        {
            mCount = 0;
        }
    }
}
