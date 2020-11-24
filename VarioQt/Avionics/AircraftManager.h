#ifndef AIRCRAFTMANAGER_H
#define AIRCRAFTMANAGER_H

#include <QObject>
#include "Aircraft.h"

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


signals:

public slots:
};

#endif // AIRCRAFTMANAGER_H
