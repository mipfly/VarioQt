#ifndef LASTLIFT_H
#define LASTLIFT_H

#include <QObject>
#include <QElapsedTimer>
#include <QList>

#include "NavigationUtils/Coord.h"
#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Speed.h"
#include "UnitsUtils/Distance.h"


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
    struct Sample { qint64 startMs, endMs; double cmps; };
    QList<Sample> mSamples;
    QElapsedTimer mClock; // standalone legacy callers only
    qint64 mLastVarioMs = -1;
    qint64 mLastCoordMs = -1;
    static const int AverageWindowMs = 3000;
    bool averageAt(qint64 timestampMs, double &cmps) const;

public:
    LastLift(double dacayCmps = 1, double minCmps = 50, QObject *parent = nullptr);
    Coord coordonate();
    double averageLift();
    void resetSourceState();
    bool available() const;
    void pushCoordAt(Coord location, qint64 timestampMs);
    void pushVerticalSpeedAt(Speed speed, qint64 timestampMs, qint64 intervalStartMs = -1);
public slots:
    void pushCoord(Coord location);
    void pushVerticalSpeed(Speed speed);
signals:
    void liftDir(Angle dir);
    void liftDist(Distance dist);
};

#endif // LASTLIFT_H
