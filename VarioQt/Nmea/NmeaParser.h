#ifndef NMEAPARSER_H
#define NMEAPARSER_H

#include <QObject>
#include <QDate>
#include <QQueue>
#include "Avionics/FlightDataRouter.h"

#include "NavigationUtils/Coord.h"
#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Speed.h"
#include "UnitsUtils/Height.h"

class NmeaParser : public QObject
{
    Q_OBJECT
public:
    explicit NmeaParser(QObject *parent = nullptr);
    FlightDataRouter::Token deliveryToken() const { return mDeliveryToken; }
    bool bindFlightRouter(FlightDataRouter &router);
    void resetFlightValidity() { mFixValid = false; }

private:
    bool mFixValid = false;
    FlightDataRouter::Token mDeliveryToken;
    QPointer<FlightDataRouter> mRouter;
    bool mWasRouterBound = false;
    bool mParsing = false, mDrainScheduled = false;
    QQueue<FlightAcquisitionItem> mPendingAcquisition;
    void drainAcquisition();
    void scheduleAcquisitionDrain();
    void parseSentence(const FlightAcquisitionItem &item);

    void processRMC(QString msg);
    void processGVAR(QString msg);
    void processGVARRAW(QString msg);
    void processSVAR(QString msg);
    void processGGA(QString msg);
    void processGPRO(QString msg);
    void processFSCL(QString msg);
    void processGVER(QString msg);
    void processGSN(QString msg);
    void processGBAT(QString msg);

signals:
    void flightFieldUnavailable(int field); // FlightDataRouter::Field index
    void gpsMessageReceived(const QString &msg);
    void gpsMessageReceivedInternal(const QString &msg);
    // Same admission as above, with the original source token and ingress.
    void gnssSentenceAccepted(const FlightAcquisitionItem &item);
    void fixCoordonateReceived(Coord coord);
    void fixSpeedReceived(Speed speed);
    void fixCourseReceived(Angle degree);
    void fixSpeedCourseReceived(Angle course, Speed speed);
    void fixHeightReceived(Height height);

    void fixTimeStrReceived(QString fixTime);
    void fixDateStrReceived(QString date);
    void fixDateTimeStrReceived(QString fixDate,QString fixTime);

    void varioVerticalSpeedChanged(Speed speed);
    void varioMslHeightChanged(Height height);

    void varioFirmwareVersionReceived(QString version);
    void varioSerialNumberReceived(QString serial);

    void btRpmReceived(int rpm);
    void btFuelConsumptionReceived(int consumption);
    void btFuelCountReceived(int fuelCount);
    void btFuelResetButtonIndexReceived(int index);
    void btFuelCapacytiReceived(int cDry,int cAct, int cWet);

    void fixDataGood();
    void fixSignalGood(bool fixGood);

    void fixHdopReceived(float hdop);

    /* Geoid separation (undulation) from GGA, in metres: the height of the
       WGS84 ellipsoid above mean sea level. FLARM works in the ellipsoidal
       frame, so the module needs this to place itself and its targets. */
    void fixGeoidSeparationReceived(float meters);

    void varioDinamicPressureChanged(float mBar);

    void rawDataReceived(SensorData sensorData);

    // Battery signals from $GBAT sentence
    // voltageUv: battery voltage in microvolts (e.g. 3810000 for 3.81V)
    // levelPercent: battery level 0-100
    // charging: true if currently charging
    void batteryVoltageReceived(int32_t voltageUv);
    void batteryLevelReceived(int16_t levelPercent);
    void batteryChargingReceived(bool charging);

public slots:
    // Compatibility for synchronous boot LIVE/developer callers only. Never
    // acquire a new generation at parse time; production uses parseAcquisition.
    void parseMessage(QString msg);
    void parseAcquisition(FlightAcquisitionItem item);
};

#endif // NMEAPARSER_H
