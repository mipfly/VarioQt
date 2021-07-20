#include "Ppg.h"
#include <QDebug>

void Ppg::setFuelResetLiters(float fuelResetLiters)
{
    mFuelResetLiters = fuelResetLiters;
    mFirstFuelIndexReceived = false;
}

float Ppg::fuelLevelLiters()
{
    return mFuelResetLiters - (mFuelCount - mFuelResetCount) * fuelIndexToLiters;
}

float Ppg::fuelConsumptionLitersPerHour()
{
    return mFuelConsumptionBuffer.average()/1000;
}

Ppg::Ppg(QObject *parent) : QObject(parent)
{
    mRpmBuffer.setSize(2);
    mFuelConsumptionBuffer.setSize(2);
}

int Ppg::rmpAverage()
{
    return mRpmBuffer.average();
}

void Ppg::setRpm(int rpm)
{
    mRpm = rpm;
    mRpmBuffer.pushValue(rpm);
    if(mRpmBuffer.dataGood())
        emit rpmAverageChanged(mRpmBuffer.average());
}

void Ppg::setFuelCount(int count)
{
    if(!mFirstFuelIndexReceived)
    {
        mFirstFuelIndexReceived = true;
        mFuelResetCount = count;
    }
    if(count < mFuelResetCount)
    {
        mFuelResetLiters = fuelLevelLiters();
        mFuelResetCount = count;
    }
    mFuelCount = count;
    //qDebug()<<"Fuel level="<<fuelLevelLiters()<<" Liters";
    emit fuelLevelChanged(fuelLevelLiters());
}

void Ppg::setFuelConsumption(int consumption)
{
    mFuelConsumptionBuffer.pushValue(consumption);
    if(mFuelConsumptionBuffer.dataGood())
    {
        emit fuelAverageChanged(mFuelConsumptionBuffer.average());
    }
}

void Ppg::setTemp1(int temp)
{
    mTemp1 = temp;
}

void Ppg::setTemp2(int temp)
{
    mTemp2 = temp;
}

void Ppg::setCapacitiveNow(int cDry, int cAct, int cWet)
{
    PpgCapacitiveMark markNow;
    markNow.cDry = cDry;
    markNow.cActl = cAct;
    markNow.cWet = cWet;
    capacitiveFuel.setNow(markNow);
}
