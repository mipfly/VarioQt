#ifndef FANETPLUSINTERFACE_H
#define FANETPLUSINTERFACE_H

#include <QObject>
#include <QSerialPort>
#include <QTimer>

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
public:
    FanetPlusInterface(QObject *parent=nullptr);
    void querrySerialNumber();
    void querryExpirationDate();
    void enableFlarm();
    void disableFlarm();
    void enableDonglePower();

private:
    void processFanetMessage(QString msg);

private slots:
    void dataReady();
    void transmitStateData();
};

#endif // FANETPLUSINTERFACE_H
