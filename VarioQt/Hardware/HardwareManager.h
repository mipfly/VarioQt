#ifndef HARDWAREMANAGER_H
#define HARDWAREMANAGER_H

#include <QObject>


#include "SysGpio.h"
#include "GpioEmulator.h"
#include "MipFlyOne.h"
#include "DataSources/LocalServer.h"

class HardwareManager : public QObject
{
    Q_OBJECT
private:
    explicit HardwareManager(QObject *parent = nullptr);
    virtual ~HardwareManager() {}
    SysGpio btn1;
    SysGpio btn2;
    SysGpio btn3;
    SysGpio btnPower;

    void connectTakeoffSignals();

public:
    GpioEmulator gpioEmulator;
    static HardwareManager & instance()
    {
        static HardwareManager instance;
        return instance;
    }

    LocalServerConnection gpsServ;
    LocalServerConnection varioServ;
    LocalServerConnection loggerServ;

signals:
    void gpioPressed(int button);
    void gpioLongPressed(int button);

private slots:
    void doTakeoff();
    void doLand();
};

#endif // HARDWAREMANAGER_H
