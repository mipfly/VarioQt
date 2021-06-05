#ifndef FLIGHTLOGMANAGER_H
#define FLIGHTLOGMANAGER_H

#include <QObject>
#include <QString>
#include "FlightLog.h"
#include "AircraftManager.h"
#include "NavigationWaypoint/TaskManager.h"

class FlightLogManager : public QObject
{
    Q_OBJECT
    explicit FlightLogManager(QObject *parent = nullptr);
    virtual ~FlightLogManager(){}
public:
    static FlightLogManager & instance()
    {
        static FlightLogManager instance;
        return instance;
    }

    void doTakeoffLog();
    void doLandLog();
    FlightLog flightLog;
    int tpindex;


    void doTurnPoint(int tpind);
private:

signals:

public slots:
};

#endif // FLIGHTLOGMANAGER_H
