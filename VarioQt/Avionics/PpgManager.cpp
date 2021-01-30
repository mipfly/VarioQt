#include "PpgManager.h"

#include <math.h>

#include <QSettings>

PpgManager::PpgManager(QObject *parent) : QObject(parent)
{
    QSettings settings;
    mFuelTotal = settings.value("PpgManager/FuelTotal",0.5).toFloat();
    mMaxRpm = settings.value("PpgManager/MaxRpm",7000).toInt();
    ppg.setFuelResetLiters(settings.value("PpgManager/FuelLevel",mFuelTotal).toFloat());
    mBtFuelResetButtonIndex = settings.value("PpgManager/BtFuelResetButtonIndex",7000).toInt();
    connect(&ppg,&Ppg::fuelLevelChanged,this,&PpgManager::setActualFuel);
}

void PpgManager::setFuelTotal(float liters)
{
    QSettings settings;
    mFuelTotal = liters;
    settings.setValue("PpgManager/FuelTotal",mFuelTotal);
}

float PpgManager::fuelTotal()
{
    return mFuelTotal;
}

void PpgManager::setMaxRpm(int rpm)
{
    QSettings settings;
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
        QSettings settings;
        settings.setValue("PpgManager/BtFuelResetButtonIndex",index);
        ppg.setFuelResetLiters(mFuelTotal);
    }
}

void PpgManager::setActualFuel(float liters)
{
    //save new fuel level every 100 ml
    if(fabs(liters-mSavedFuelLevel)>0.1)
    {
        QSettings settings;
        mSavedFuelLevel = liters;
        settings.setValue("PpgManager/FuelLevel",liters);
    }
}
