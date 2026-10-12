#ifndef VARIOAVERAGE_H
#define VARIOAVERAGE_H

#include <QObject>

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
    void resetSourceState();
    bool climbAvailable() const { return total200msClimbTicks > 0; }
    bool sinkAvailable() const { return total200msSinkTicks > 0; }

    Speed averageClimb();
    Speed averageSink();
private:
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
