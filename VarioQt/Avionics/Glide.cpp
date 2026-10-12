#include "Glide.h"

float Glide::value() const
{
    return mValue;
}

Glide::Glide(QObject *parent) : QObject(parent)
{

}

void Glide::setAverageSeconds(int seconds)
{
    mClimbBuffer.setSize(seconds * 10);
    mSpeedBuffer.setSize(seconds * 10);
}

void Glide::setSpeed(Speed speed)
{
    mGndSpeed = speed;
    mSpeedAvailable = true;
}

void Glide::setVerticalSpeed(Speed speed)
{
    if (mSourceWasReset && !mSpeedAvailable) return;
    mClimbBuffer.pushValue(speed.value()*100);
    mSpeedBuffer.pushValue(mGndSpeed.value()*100);

    if(mClimbBuffer.dataGood() && mSpeedBuffer.dataGood())
    {
        float averageClimb = mClimbBuffer.average();
        if(averageClimb!=0)
        {
            mValue = mSpeedBuffer.average() / averageClimb * -1;
            mAvailable = true;
            emit glideChanged(mValue);
        }
    }
}

void Glide::resetSourceState()
{
    mSourceWasReset = true;
    mClimbBuffer.reset(); mSpeedBuffer.reset();
    mGndSpeed = Speed(); mValue = 0; mAvailable = mSpeedAvailable = false;
}
