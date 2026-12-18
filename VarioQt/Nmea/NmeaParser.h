#ifndef NMEAPARSER_H
#define NMEAPARSER_H

#include <QObject>
#include <QDate>
#include <QQueue>
#include <QTimer>
#include <QElapsedTimer>
#include <QDeadlineTimer>
#include <functional>
#include "Avionics/FlightDataRouter.h"

#include "NavigationUtils/Coord.h"
#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Speed.h"
#include "UnitsUtils/Height.h"
#include "DataSources/FanetPlusManager.h"

class NmeaParser : public QObject
{
    Q_OBJECT
public:
    explicit NmeaParser(QObject *parent = nullptr);
    // LIVE RMC/GGA stay current for this long (10 periods at 5 Hz, 2 at 1 Hz).
    static const qint64 NavigationTimeoutMs = 2000;
    QDeadlineTimer navigationDeadline() const; // owner-thread projection of GPS-4 freshness
    void setMonotonicClock(std::function<qint64()> now) { mNow = now; }
    FlightDataRouter::Token deliveryToken() const { return mDeliveryToken; }
    bool bindFlightRouter(FlightDataRouter &router);
    void resetFlightValidity();

private:
    bool mFixValid = false;
    // Monotonic receipt of the last well-formed RMC, GGA with a fix, and GGA
    // reporting no fix; -1 when nothing current is held.
    qint64 mRmcAt = -1, mGgaAt = -1, mGgaNoFixAt = -1;
    QString mHeldRmc; // RMC "A" waiting for GGA to stop reporting no fix
    FlightIngress mChannel = FlightIngress::Receiver, mRmcChannel = FlightIngress::Receiver;
    std::function<qint64()> mNow;
    QElapsedTimer mClock;
    QTimer mExpiryTimer;
    qint64 monotonicNow() const;
    void watchFreshness();
    bool beginLossPublication();
    void loseNavigation();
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
    void processPADSL(QString msg);
    void processPFNT(QString msg);

    /* Geoid separation from our own last GGA, used to bring ADS-L targets
       (reported against the WGS84 ellipsoid) to mean sea level. */
    float mGeoidSeparation = 0.0f;
    bool mGeoidSeparationValid = false;

public:
    /* True when the sentence has a well-formed *hh trailer matching the XOR
       of the characters between '$' and '*'. */
    static bool nmeaChecksumOk(const QString &msg);

signals:
    void receiverDataLost(); // no current RMC: silence or lost receiver link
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

    /* An aircraft heard by the vario board's ADS-L radio ($PADSL,T). */
    void adslTrafficReceived(const FanetPlusCraft &craft);

    /* An aircraft or ground station heard by the vario board's FANET
       receiver ($PFNT,T / $PFNT,G). */
    void fanetTrafficReceived(const FanetPlusCraft &craft);

    /* $PFNT,N: pilot name for a FANET address (manufacturer << 16 | id). */
    void fanetNameReceived(quint32 address, const QString &name);

    /* $PCAL (IMU calibration progress from the vario board), checksum
       verified, split on commas without the *hh trailer. */
    void pcalReceived(const QStringList &fields);
    /* $PMAG (magnetometer: info, calibration samples, stored calibration)
       and $PHDG (heading, 10 Hz) from the vario board, checksum verified,
       split like $PCAL. See Hardware/MagnetometerManager.h. */
    void pmagReceived(const QStringList &fields);
    void phdgReceived(const QStringList &fields);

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
    // Runs on a timer, so data expires even when nothing arrives.
    void expireNavigation();
    void navigationLinkLost(); // the internal receiver connection dropped
};

#endif // NMEAPARSER_H
