#ifndef PPG_H
#define PPG_H

#include <QObject>
#include "Utils/CircularBuffer.h"
#include "PpgCapacitiveFuel.h"

class Ppg : public QObject
{
    Q_OBJECT
    const double fuelIndexToLiters = 0.000095238;

    int mRpm;
    int mFuelCount = 0;
    int mFuelResetCount = 0;
    float mFuelResetLiters;
    float mFuelTotalLiters;

    int mTemp1;
    int mTemp2;

    bool mFirstFuelIndexReceived = false;
    CircularBuffer mRpmBuffer;
    CircularBuffer mFuelConsumptionBuffer;

public:
    explicit Ppg(QObject *parent = nullptr);
    int rmpAverage();

    void setFuelResetLiters(float fuelResetLiters);
    float fuelLevelLiters();
    float fuelConsumptionLitersPerHour();
    PpgCapacitiveFuel capacitiveFuel;

signals:
    void rpmAverageChanged(int rpm);
    void fuelAverageChanged(int fuelAvg);
    void fuelLevelChanged(float liters);

public slots:
    void setRpm(int rpm);
    void setFuelCount(int count);
    void setFuelConsumption(int consumption);
    void setTemp1(int temp);
    void setTemp2(int temp);
    void setCapacitiveNow(int cDry,int cAct, int cWet);
};

#endif // PPG_H
