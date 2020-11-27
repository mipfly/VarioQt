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
}

