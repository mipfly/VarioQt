#ifndef FLIGHTTRAIL_H
#define FLIGHTTRAIL_H

#include <QList>
#include <QObject>

#include "NavigationUtils/Coord.h"
#include "UnitsUtils/Height.h"
#include "UnitsUtils/Speed.h"
#include "FlightDataFrame.h"

class FlightTrailPoint
{
public:
    FlightTrailPoint(Coord c,Speed vs,Height h);
    Coord possition;
    Height height;
    Speed verticalSpeed;
    qint64 tMs = -1;
    FlightDataFrame::AltitudeReference heightReference = FlightDataFrame::AltitudeReference::Unknown;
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
    qint64 mLastPositionMs = -1;

    QList<FlightTrailPoint> mTrail;
public:
    FlightTrail(int length);
    void resetSourceState();
    void invalidateInputs() { mHeightSet = mVerticalSpeedSet = false; }
    bool inputsAvailable() const { return mVerticalSpeedSet && mHeightSet; }

    const QList<FlightTrailPoint>& trail() const;
    void pushObservation(Coord pos, Height height, bool heightAvailable, Speed vario,
                         bool varioAvailable, qint64 timestampMs,
                         FlightDataFrame::AltitudeReference reference);

public slots:
    void pushPossition(Coord pos);
    void pushHeight(Height height);
    void pushVerticalSpeed(Speed speed);
};

#endif // FLIGHTTRAIL_H
