#ifndef AIRCRAFTMANAGER_H
#define AIRCRAFTMANAGER_H

#include <QObject>
#include "Aircraft.h"
#include "TakeoffDetect.h"
#include "LastLift.h"

class AircraftManager : public QObject
{
    Q_OBJECT
    explicit AircraftManager(QObject *parent = nullptr);
    virtual ~AircraftManager() {}
public:
    static AircraftManager & instance()
    {
        static AircraftManager instance;
        return instance;
    }
    Aircraft aircraft;
    TakeoffDetect takeoffDetect;
    LastLift lastLift;

signals:

public slots:

private slots:
    void doTakeoff();
    void doLand();
};

#endif // AIRCRAFTMANAGER_H
