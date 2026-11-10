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
    mTemporalClimb.setWindow(qint64(seconds)*1000);
    mTemporalSpeed.setWindow(qint64(seconds)*1000);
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
    mTemporalActive = false;
    mTemporalClimb.reset(); mTemporalSpeed.reset();
    mSourceWasReset = true;
    mClimbBuffer.reset(); mSpeedBuffer.reset();
    mGndSpeed = Speed(); mValue = 0; mAvailable = mSpeedAvailable = false;
}

void Glide::pushObservation(Speed ground, Speed vertical, qint64 timeMs, qint64 intervalStartMs)
{
    const double gs = ground.value()*100, vs = vertical.value()*100;
    if (!std::isfinite(gs) || !std::isfinite(vs) || gs < 0
            || gs > 2147483647.0 || std::abs(vs) > 2147483647.0) { resetSourceState(); return; }
    if (timeMs == mTemporalClimb.lastTime()) return;
    mTemporalActive = true;
    mAvailable = false;
    mTemporalSpeed.push(static_cast<int>(gs), timeMs, intervalStartMs);
    mTemporalClimb.push(static_cast<int>(vs), timeMs, intervalStartMs);
    double climb, speed;
    mSpeedAvailable = true;
    if (mTemporalClimb.average(climb) && mTemporalSpeed.average(speed) && climb != 0) {
        mValue = -speed/climb; mAvailable = true; emit glideChanged(mValue);
    }
}
