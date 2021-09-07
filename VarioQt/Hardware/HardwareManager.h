#ifndef HARDWAREMANAGER_H
#define HARDWAREMANAGER_H

#include <QObject>


#include "SysGpio.h"
#include "GpioEmulator.h"
#include "MipFlyOne.h"
#include "DataSources/LocalServer.h"
#include "DataSources/RawWebReplay.h"
#include "DataSources/BluetoothPrometeusInterface.h"
#include "DataSources/BluetoothSpeedInterface.h"
#include "DataSources/RawLogger.h"
#include "Hardware/FanetPlusInterface.h"
#include "Threads/InputThread.h"
#include "Threads/Fb2SPIThread.h"

class HardwareManager : public QObject
{
    Q_OBJECT
private:
    explicit HardwareManager(QObject *parent = nullptr);
    virtual ~HardwareManager();
    SysGpio btn1;
    SysGpio btn2;
    SysGpio btn3;
    SysGpio btnPower;
    BluetoothPrometeusInterface *mPrometeusInterface;
    BluetoothSpeedInterface *mSpeedInterface;

    void connectTakeoffSignals();
    void connectAirspaceThreadSignals();

    RawWebReplay mRawWebReplay;
    RawLogger mRawLogger;
    FanetPlusInterface mFanetPlusInterface;

public:
#ifdef __ARMEL__
    Fb2SPIThread fbThread;
#endif

    InputThread inputThread;
    GpioEmulator gpioEmulator;
    static HardwareManager & instance()
    {
        static HardwareManager instance;
        return instance;
    }

    LocalServerConnection gpsServ;
    LocalServerConnection varioServ;
    LocalServerConnection loggerServ;

    const int RESETPINNUMBER = 134;

    void enableReceive();
    void disableReceive();
    void startRec(QString igcName);
    void stopRec();
    void requestSerialNumber();

    FanetPlusInterface &fanetPlusInterface();

signals:
    void gpioPressed(int button);
    void gpioLongPressed(int button);
    void gpioDown(int button);
    void gpioRepeatedPressed(int button);

private slots:
    void doTakeoff();
    void doLand();
    void varioDataReceived(QString msg);
};

#endif // HARDWAREMANAGER_H
