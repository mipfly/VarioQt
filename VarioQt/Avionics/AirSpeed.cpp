#include "AirSpeed.h"

#include <cmath>
#include <QDebug>

#include "Application/VarioQSettings.h"
#include "AircraftManager.h"
#include "Application/VarioQSettings.h"

AirSpeed::AirSpeed(QObject *parent) : QObject(parent)
{
    VarioQSettings settings;
    mPressureCoefficient = settings.value("AirSpeed/PressureCoefficient",100).toInt();
    mTecCoefficient = settings.value("AirSpeed/TecCoefficient",100).toInt();
    mTasAverageNum = settings.value("AirSpeed/TasAverageNum",20).toInt();
}

int AirSpeed::vhVar() const
{
    return mVhVar;
}

int AirSpeed::pressureCoefficient() const
{
    return mPressureCoefficient;
}

void AirSpeed::setPressureCoefficient(int pressureCoefficient)
{
    VarioQSettings settings;
    mPressureCoefficient = pressureCoefficient;
    settings.setValue("AirSpeed/PressureCoefficient",mPressureCoefficient);
}

int AirSpeed::tecCoefficient() const
{
    return mTecCoefficient;
}

void AirSpeed::setTecCoefficient(int tecCoefficient)
{
    VarioQSettings settings;
    mTecCoefficient = tecCoefficient;
    settings.setValue("AirSpeed/TecCoefficient",mTecCoefficient);
}

int AirSpeed::tasAverageNum() const
{
    return mTasAverageNum;
}

void AirSpeed::setTasAverageNum(int tasAverageNum)
{
    VarioQSettings settings;
    mTasAverageNum = tasAverageNum;
    settings.setValue("AirSpeed/TasAverageNum",mTasAverageNum);
}

Speed AirSpeed::tas() const
{
    return mTas;
}

void AirSpeed::resetSourceState()
{
    mTasAvailable = false; mTasAvgMps = 0; mTasAvgOld = 0;
    mIAS = Speed(); mTas = Speed(); mVhVar = 0;
}

void AirSpeed::dinamicPressureReceived(float mBar)
{
    float dinPressure = mBar * mPressureCoefficient / 100.0;
    int mslHeightMeters = AircraftManager::instance().aircraft.mslHeight().toMeters();

    float airDensity = 1.225 - 0.425 * mslHeightMeters/3000;

    float TAS = sqrt(fabs(dinPressure)*2/airDensity);

    if(TAS == TAS)
    {
        mTasAvgMps = (mTasAvgMps * (mTasAverageNum-1) + TAS)/mTasAverageNum;

        float VVariance = mTasAvgMps - mTasAvgOld;
        mTasAvgOld = mTasAvgMps;
        mVhVar = -mTasAvgMps/9.81 * VVariance * 10 * 100;
        mTas = Speed(mTasAvgMps);
        mTasAvailable = true;
        emit tasReceived(mTasAvgMps*3.6);
    }
}
