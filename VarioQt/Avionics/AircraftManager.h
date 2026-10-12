#ifndef AIRCRAFTMANAGER_H
#define AIRCRAFTMANAGER_H

#include <QObject>
#include "Aircraft.h"
#include "TakeoffDetect.h"
#include "LastLift.h"
#include "FlightTrail.h"

class AircraftManager : public QObject
{
    Q_OBJECT
    explicit AircraftManager(QObject *parent = nullptr);
    virtual ~AircraftManager();
    bool mFlying = false;
    bool mTakeoffExists;
    Coord mLivePersistenceCoord;
public:
    static AircraftManager & instance()
    {
        static AircraftManager instance;
        return instance;
    }
    Aircraft aircraft;
    TakeoffDetect takeoffDetect;
    LastLift lastLift;
    FlightTrail flightTrail;

    bool flying() const;
    void resetSourceState();

    bool takeoffExists() const;

signals:

public slots:

private slots:
    void doTakeoff();
    void doLand();
};

#endif // AIRCRAFTMANAGER_H
