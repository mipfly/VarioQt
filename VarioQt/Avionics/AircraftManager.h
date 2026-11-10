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
    QPointer<FlightDataRouter> mHistoryRouter;
    QList<QMetaObject::Connection> mHistoryConnections;
    quint64 mHistoryCommit = 0;
    qint64 mHistoryTimeMs = -1, mVarioObservedMs = -1;
    quint64 mHistorySegmentCommit = 0;
    bool mHistoryTyped = false;
    QPointer<FlightDataRouter> mTemporalRouter;
    QList<QMetaObject::Connection> mTemporalConnections;
    void resetSelectedHistory();
    void resetPositionHistory();
    bool prepareHistoryTime(qint64 timestampMs, bool typed, bool discontinuity = false);
    void processHistoryPosition(Coord position, Height altitude, bool altitudeAvailable,
                                FlightDataFrame::AltitudeReference reference, qint64 timestampMs, bool varioAvailable);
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
    bool bindFlightProcessing(FlightDataRouter &router);
    bool bindTemporalProcessing(FlightDataRouter &router);
    void resetSourceState();

    bool takeoffExists() const;

signals:

public slots:

private slots:
    void doTakeoff();
    void doLand();
};

#endif // AIRCRAFTMANAGER_H
