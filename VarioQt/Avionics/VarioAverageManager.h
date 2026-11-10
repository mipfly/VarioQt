#ifndef VARIOAVERAGEMANAGER_H
#define VARIOAVERAGEMANAGER_H

#include <QObject>

#include "VarioAverage.h"
#include "UnitsUtils/Speed.h"

class VarioAverageManager : public QObject
{
    Q_OBJECT
    explicit VarioAverageManager(QObject *parent = nullptr);
    virtual ~VarioAverageManager() {}
public:
    static VarioAverageManager & instance()
    {
        static VarioAverageManager instance;
        return instance;
    }

    void pushObservation(Speed speed, qint64 timeMs, qint64 intervalStartMs = -1);
    void setAverageSeconds(int seconds);
    int averageSeconds();

    Speed averageMax() const;
    Speed average();
    Speed averageMin() const;
    void resetMinMax();
    void resetSourceState();
    bool available();
    bool extremaAvailable() const;
    bool climbAvailable() const;
    bool sinkAvailable() const;

    Speed averageClimb();
    Speed averageSink();
private:
    void updateExtrema();
    VarioAverage mVarioAverage;
    int mAverageSeconds;
    bool mExtremaAvailable = false;
    Speed mAverageMax;
    Speed mAverageMin;



signals:
    void averageMaxChanged(Speed speed);
    void averageMinChanged(Speed speed);
    void averageChanged(Speed speed);

public slots:
     void pushValue(Speed speed);
};

#endif // VARIOAVERAGEMANAGER_H
