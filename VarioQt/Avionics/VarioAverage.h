#ifndef VARIOAVERAGE_H
#define VARIOAVERAGE_H

#include <QObject>
#include "TemporalAverage.h"

#include "Utils/CircularBuffer.h"
#include "UnitsUtils/Speed.h"

class VarioAverage : public QObject
{
    Q_OBJECT
public:
    explicit VarioAverage(QObject *parent = nullptr);
    void setAverageSeconds(int seconds);
    Speed getAverageSpeed();
    bool isDataValid();
    bool temporalActive() const { return mTemporalActive; }
    void resetSourceState();
    void pushObservation(Speed speed, qint64 timeMs, qint64 intervalStartMs = -1);
    bool climbAvailable() const { return mTemporalActive ? mClimbMs > 0 : total200msClimbTicks > 0; }
    bool sinkAvailable() const { return mTemporalActive ? mSinkMs > 0 : total200msSinkTicks > 0; }

    Speed averageClimb();
    Speed averageSink();
private:
    TemporalAverage mTemporal;
    bool mTemporalActive = false;
    double mClimbIntegral = 0, mSinkIntegral = 0;
    qint64 mClimbMs = 0, mSinkMs = 0;
    CircularBuffer mClimbBuffer;
    int32_t totalClimbCm = 0;
    int32_t total200msClimbTicks = 0;

    int32_t totalSinkCm = 0;
    int32_t total200msSinkTicks = 0;

signals:
    void averageChanged(Speed speed);

public slots:
    void pushValue(Speed speed);
};

#endif // VARIOAVERAGE_H
