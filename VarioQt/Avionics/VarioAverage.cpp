#include "VarioAverage.h"

VarioAverage::VarioAverage(QObject *parent) : QObject(parent)
{

}

void VarioAverage::setAverageSeconds(int seconds)
{
    //we get a new sample every 100 ms
    mClimbBuffer.setSize(seconds*10);
}

Speed VarioAverage::getAverageSpeed()
{
    return Speed(static_cast<float>(mClimbBuffer.average())/100);
}

bool VarioAverage::isDataValid()
{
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
    return Speed(float(totalClimbCm/100)/((float)total200msClimbTicks/5));
}

Speed VarioAverage::averageSink()
{
    return Speed(float(totalSinkCm/100)/((float)total200msSinkTicks/5));
}


void VarioAverage::resetSourceState()
{
    mClimbBuffer.reset();
    totalClimbCm = total200msClimbTicks = 0;
    totalSinkCm = total200msSinkTicks = 0;
}
