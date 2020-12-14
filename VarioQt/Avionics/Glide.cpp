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
}

void Glide::setSpeed(Speed speed)
{
    mGndSpeed = speed;
}

void Glide::setVerticalSpeed(Speed speed)
{
    if(speed<0)
    {
        float glide = mGndSpeed.value()/(-speed.value());
        mClimbBuffer.pushValue(static_cast<int>(glide*100));
        if(mClimbBuffer.dataGood())
        {
            mValue = mClimbBuffer.average()/100;
            emit glideChanged(mValue);
        }
    }
}
