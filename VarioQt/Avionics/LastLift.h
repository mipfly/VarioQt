#ifndef LASTLIFT_H
#define LASTLIFT_H

#include <QObject>
#include <QTime>

#include "NavigationUtils/Coord.h"
#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Distance.h"

class LastLift : public QObject
{
    Q_OBJECT
private:
    Coord mLastLiftCoordonates;
    double mLastLiftAverageCmps;
    double mLastDecayed;
    double mDecayCmps;
    double mMinCmps;
    Coord mLastPushedCoordonate;
    QTime mTime;

public:
    LastLift(double dacayCmps = 1, double minCmps = 50, QObject *parent = nullptr);
    Coord coordonate();
    double averageLift();
public slots:
    void pushCoord(Coord location);
signals:
    void liftDir(Degree dir);
    void liftDist(Distance dist);
};

#endif // LASTLIFT_H
