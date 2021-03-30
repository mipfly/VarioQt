#include "PpgManager.h"

#include <math.h>

#include "Application/VarioQSettings.h"

PpgManager::PpgManager(QObject *parent) : QObject(parent)
{
    VarioQSettings settings;
    mFuelTotal = settings.value("PpgManager/FuelTotal",0.5).toFloat();
    mMaxRpm = settings.value("PpgManager/MaxRpm",7000).toInt();
    ppg.setFuelResetLiters(settings.value("PpgManager/FuelLevel",mFuelTotal).toFloat());
    mBtFuelResetButtonIndex = settings.value("PpgManager/BtFuelResetButtonIndex",7000).toInt();
    connect(&ppg,&Ppg::fuelLevelChanged,this,&PpgManager::setActualFuel);
}

void PpgManager::setFuelTotal(float liters)
{
    VarioQSettings settings;
    mFuelTotal = liters;
    settings.setValue("PpgManager/FuelTotal",mFuelTotal);
}

float PpgManager::fuelTotal()
{
    return mFuelTotal;
}

void PpgManager::setMaxRpm(int rpm)
{
    VarioQSettings settings;
    mMaxRpm = rpm;
    settings.setValue("PpgManager/MaxRpm",mMaxRpm);
}

int PpgManager::maxRpm()
{
    return mMaxRpm;
}

void PpgManager::setFuelButtonIndex(int index)
{
    if(index != 0 && index != mBtFuelResetButtonIndex)
    {
        mBtFuelResetButtonIndex = index;
        VarioQSettings settings;
        settings.setValue("PpgManager/BtFuelResetButtonIndex",index);
        ppg.setFuelResetLiters(mFuelTotal);
    }
}

void PpgManager::setActualFuel(float liters)
{
    //save new fuel level every 100 ml
    if(fabs(liters-mSavedFuelLevel)>0.1)
    {
        VarioQSettings settings;
        mSavedFuelLevel = liters;
        settings.setValue("PpgManager/FuelLevel",liters);
    }
}
