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
    int mRedetectTimeout = 0;
    bool mWaitForFNFOk = false;
    bool mEnabled;
public:
    FanetPlusInterface(QObject *parent=nullptr);
    void querrySerialNumber();
    void querryExpirationDate();
    void enableFlarm();
    void disableFlarm();
    void enableDonglePower();

    bool flarmDetected() const;

    bool enabled() const;
    void setEnabled(bool enabled);

private:
    void processFanetMessage(QString msg);
    void enableModuleIfRequired();

private slots:
    void dataReady();
    void transmitStateData();
};

#endif // FANETPLUSINTERFACE_H
