#include "VarioAverage.h"

VarioAverage::VarioAverage(QObject *parent) : QObject(parent)
{

}

void VarioAverage::setAverageSeconds(int seconds)
{
    //we get a new sample every 100 ms
    mClimbBuffer.setSize(seconds*10);
    mTemporal.setWindow(qint64(seconds)*1000);
}

Speed VarioAverage::getAverageSpeed()
{
    if (mTemporalActive) { double value = 0; mTemporal.average(value); return Speed(value/100); }
    return Speed(static_cast<float>(mClimbBuffer.average())/100);
}

bool VarioAverage::isDataValid()
{
    if (mTemporalActive) { double value; return mTemporal.average(value); }
    return mClimbBuffer.dataGood();
}

void VarioAverage::pushValue(Speed speed)
{
    mClimbBuffer.pushValue(speed.value()*100);
    if(mClimbBuffer.dataGood())emit averageChanged(Speed(static_cast<float>(mClimbBuffer.average())/100));

    //only consider instant climbs larger than 1m/s
    int cmps = speed.value()*100;
    if(cmps>50)
    {
        totalClimbCm += cmps/5;
        total200msClimbTicks ++;
    }
    //only consider instant sink larger than 1.5m/s
    if(cmps<-150)
    {
        totalSinkCm += cmps/5;
        total200msSinkTicks ++;
    }
}

Speed VarioAverage::averageClimb()
{
    if (mTemporalActive) return Speed(mClimbMs ? mClimbIntegral/mClimbMs/100 : 0);
    return Speed(float(totalClimbCm/100)/((float)total200msClimbTicks/5));
}

Speed VarioAverage::averageSink()
{
    if (mTemporalActive) return Speed(mSinkMs ? mSinkIntegral/mSinkMs/100 : 0);
    return Speed(float(totalSinkCm/100)/((float)total200msSinkTicks/5));
}


void VarioAverage::resetSourceState()
{
    mTemporal.reset(); mTemporalActive = false;
    mClimbIntegral = mSinkIntegral = 0; mClimbMs = mSinkMs = 0;
    mClimbBuffer.reset();
    totalClimbCm = total200msClimbTicks = 0;
    totalSinkCm = total200msSinkTicks = 0;
}

void VarioAverage::pushObservation(Speed speed, qint64 timeMs, qint64 intervalStartMs)
{
    const double raw = speed.value()*100;
    if (!std::isfinite(raw) || std::abs(raw) > 2147483647.0) { resetSourceState(); return; }
    const double cmps = static_cast<int>(raw); // preserve cm/s quantization
    const qint64 previous = mTemporal.lastTime();
    if (timeMs == previous) return;
    if (previous >= 0 && (timeMs < previous || timeMs - previous > 5000
            || (intervalStartMs >= 0 && intervalStartMs != previous))) resetSourceState();
    mTemporalActive = true;
    const qint64 start = intervalStartMs >= 0 ? intervalStartMs : mTemporal.lastTime();
    if (!mTemporal.push(cmps, timeMs, intervalStartMs)) return;
    const qint64 dt = timeMs - start;
    if (cmps > 50) { mClimbIntegral += cmps*dt; mClimbMs += dt; }
    if (cmps < -150) { mSinkIntegral += cmps*dt; mSinkMs += dt; }
    if (isDataValid()) emit averageChanged(getAverageSpeed());
}
