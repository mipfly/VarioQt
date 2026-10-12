#ifndef LASTLIFT_H
#define LASTLIFT_H

#include <QObject>
#include <QTime>

#include "NavigationUtils/Coord.h"
#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Speed.h"
#include "UnitsUtils/Distance.h"
#include "VarioAverage.h"

class LastLift : public QObject
{
    Q_OBJECT
private:
    Coord mLastLiftCoordonates;
    double mLastLiftAverageCmps = 0;
    double mLastDecayed = 0;
    bool mAvailable = false;
    double mDecayCmps;
    double mMinCmps;
    Coord mLastPushedCoordonate;
    QTime mTime;
    VarioAverage mVarioAverage;

public:
    LastLift(double dacayCmps = 1, double minCmps = 50, QObject *parent = nullptr);
    Coord coordonate();
    double averageLift();
    void resetSourceState();
    bool available() const;
public slots:
    void pushCoord(Coord location);
    void pushVerticalSpeed(Speed speed);
signals:
    void liftDir(Angle dir);
    void liftDist(Distance dist);
};

#endif // LASTLIFT_H
