#ifndef FANETPLUSINTERFACE_H
#define FANETPLUSINTERFACE_H

#include <QObject>
#include <QSerialPort>
#include <QTimer>
#include <QDate>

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
public:
    FanetPlusInterface(QObject *parent=nullptr);
    void querrySerialNumber();
    void querryExpirationDate();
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
private:
    void processFanetMessage(QString msg);
    void enableModuleIfRequired();

private slots:
    void dataReady();
    void transmitStateData();

signals:
    void statusUpdated();
    void fanetMessageReceived(QString msg);
    void updateFinished();
    void updateProgress(int prc);
};

#endif // FANETPLUSINTERFACE_H
