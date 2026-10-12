#ifndef FANETPLUSINTERFACE_H
#define FANETPLUSINTERFACE_H

#include <QObject>
#include <QSerialPort>
#include <QTimer>
#include <QDate>
#include <QDateTime>
#include <QElapsedTimer>

#include "SysGpio.h"

class FanetPlusInterface : public QObject
{
    Q_OBJECT
    QSerialPort mSerial;
    SysGpio mPowerEn;
    SysGpio mReset;
    SysGpio mBootload;
    bool mFlarmDetected = false;
    QTimer mRetransmitTimer;
    int mRedetectTimeout = 0;
    bool mWaitForFNFOk = false;
    bool mEnabled;
    bool mReceiveEnabled;
    bool mFlarmEnabled;
    QString mId = "";
    QDate mFlarmExpiration;
    bool mInhibitTransmit = false;

    /* State fed to the module has to come from the GNSS sentences: FLARM only
       operates when it is given UTC and the geoid separation, and both must
       belong to the same fix as the position. */
    QDateTime mGpsUtc;
    QElapsedTimer mGpsUtcAge;
    float mGeoidSeparation = 0.0f;
    bool mGeoidSeparationValid = false;
public:
    FanetPlusInterface(QObject *parent=nullptr);
    // Does not touch module settings/pins or the firmware-update inhibit.
    void resetFlightTelemetry();

    /* Stop driving the module's control pins. */
    void releasePins();

    void querrySerialNumber();
    void querryExpirationDate();
    void configureAircraftType();
    void flarmEnable(bool enable);
    void receiveEnable(bool enable);

    bool flarmDetected() const;

    bool enabled() const;
    void setEnabled(bool enabled);

    bool receiveEnabled() const;
    void setReceiveEnabled(bool enabled);

    bool flarmEnabled() const;
    void setFlarmEnabled(bool enabled);

    QString id() const;

    QDate flarmExpiration() const;

    void flash();

public slots:
    /* Driven by the GPS sentences, once per second each. */
    void setGpsDateTimeStr(QString fixDate, QString fixTime);
    void setGeoidSeparation(float meters);

private:
    bool flightOutputAllowed();
    quint64 mFlightGeneration = 0;
    void processFanetMessage(QString msg);
    void enableModuleIfRequired();

private slots:
    void dataReady();
    void transmitStateData();
    void retransmitTimerTick();

signals:
    void statusUpdated();
    void fanetMessageReceived(QString msg);
    void updateFinished();
    void updateProgress(int prc);
};

#endif // FANETPLUSINTERFACE_H
