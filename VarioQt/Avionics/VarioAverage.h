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

private:
    CircularBuffer mClimbBuffer;

signals:
    void averageChanged(Speed speed);

public slots:
    void pushValue(Speed speed);
};

#endif // VARIOAVERAGE_H
