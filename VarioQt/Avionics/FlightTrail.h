#ifndef FLIGHTTRAIL_H
#define FLIGHTTRAIL_H

#include <QList>
#include <QObject>

#include "NavigationUtils/Coord.h"
#include "UnitsUtils/Height.h"
#include "UnitsUtils/Speed.h"

class FlightTrailPoint
{
public:
    FlightTrailPoint(Coord c,Speed vs,Height h);
    Coord possition;
    Height height;
    Speed verticalSpeed;
};

class FlightTrail : public QObject
{
    Q_OBJECT
private:
    int mLength;
    Height mHeight;
    Speed mVerticalSpeed;

    bool mVerticalSpeedSet = false;
    bool mHeightSet = false;

    QList<FlightTrailPoint> mTrail;
public:
    FlightTrail(int length);
    void resetSourceState();
    bool inputsAvailable() const { return mVerticalSpeedSet && mHeightSet; }

    const QList<FlightTrailPoint>& trail() const;

public slots:
    void pushPossition(Coord pos);
    void pushHeight(Height height);
    void pushVerticalSpeed(Speed speed);
};

#endif // FLIGHTTRAIL_H
