#ifndef AIRSPEED_H
#define AIRSPEED_H

#include <QObject>

#include "UnitsUtils/Speed.h"

class AirSpeed : public QObject
{
    Q_OBJECT
public:
    explicit AirSpeed(QObject *parent = nullptr);

    int vhVar() const;

    int pressureCoefficient() const;
    void setPressureCoefficient(int pressureCoefficient);

    int tecCoefficient() const;
    void setTecCoefficient(int tecCoefficient);

    int tasAverageNum() const;
    void setTasAverageNum(int tasAverageNum);

    Speed tas() const;
    // Neutral invalidation; no settings writes or fabricated measurement signal.
    void resetSourceState();
    bool tasAvailable() const { return mTasAvailable; }
    bool energyCompensationAvailable() const { return mTasAvailable; }
    void invalidateOutputs() { mTasAvailable = false; } // retain filters and numeric backing
    bool iasAvailable() const { return false; } // current pressure path does not measure IAS

private:
    int mPressureCoefficient = 100;
    int mTecCoefficient = 100;
    int mTasAverageNum = 20;

    float mTasAvgMps = 0;
    float mTasAvgOld = 0;

    Speed mIAS;
    Speed mTas;

    int mVhVar = 0;
    bool mTasAvailable = false;
signals:
    void tasReceived(float tasKmh);

public slots:
    void dinamicPressureReceived(float mBar);

};

#endif // AIRSPEED_H
