#ifndef PPGMANAGER_H
#define PPGMANAGER_H

#include <QObject>
#include "Ppg.h"

class PpgManager : public QObject
{
    Q_OBJECT
    explicit PpgManager(QObject *parent = nullptr);
    virtual ~PpgManager() {}
    float mFuelTotal = 0;
    int mMaxRpm = 0;
    float mSavedFuelLevel = 0;
    int mBtFuelResetButtonIndex;
public:
    static PpgManager & instance()
    {
        static PpgManager instance;
        return instance;
    }
    Ppg ppg;
    void setFuelTotal(float liters);
    float fuelTotal();

    void setMaxRpm(int rpm);
    int maxRpm();


signals:

public slots:
    void setFuelButtonIndex(int index);

private slots:
    void setActualFuel(float liters);
};

#endif // PPGMANAGER_H
