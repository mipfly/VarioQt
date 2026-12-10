#ifndef HARDWAREMANAGER_H
#define HARDWAREMANAGER_H

#include <QObject>
#include <memory>
#include "Hardware/BatteryProvider.h"
class BatteryRuntime;

#include "SysGpio.h"
#include "GpioEmulator.h"
#include "DataSources/LocalServer.h"
#ifdef VARIOQT_DOCSHOOTER
#include "DataSources/RawWebReplay.h"
#endif
#include "Connectivity/Ble/BleCentralHub.h"
#include "DataSources/RawLogger.h"
#include "Hardware/FanetPlusInterface.h"
#include "Threads/InputThread.h"
#include "Utils/Matrix3X3.h"
#include "Threads/Fb2SPIThread.h"
#include <Eigen/Geometry>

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
    BleCentralHub *mBleCentral = nullptr;

    std::unique_ptr<BatteryRuntime> mBatteryRuntime;
    void initializePlatformHardware();
    void startPlatformInput();
    void connectTakeoffSignals();
    void connectAirspaceThreadSignals();

#ifdef VARIOQT_DOCSHOOTER
    RawWebReplay mRawWebReplay; // developer-only DocShooter replay; absent from OneX
#endif
    RawLogger mRawLogger;
    FanetPlusInterface mFanetPlusInterface;
    bool mLastStopRecordingDispatched = false;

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

    /* Leave no pin driven. Called on the way to power off or reboot. */
    void releaseAllGpio();

    // Cached detached snapshot; application-thread consumers only.
    BatteryProvider::Snapshot batterySnapshot() const;

    // $CRECEN / $CRECDIS on the logger Cmd channel. Written = flushed to the local socket,
    // not an acknowledgement that the logger reopened or released the serial ports.
    LocalServerConnection::CommandResult enableReceive();
    LocalServerConnection::CommandResult disableReceive();
    void startRec(QString igcName);
    bool stopRec();
    // Local transmission outcome only: success never means the logger started or finalized a file.
    void reportRecordingCommand(const char *command, LocalServerConnection::CommandResult result);
    bool lastStopRecordingDispatched() const { return mLastStopRecordingDispatched; }
    void requestSerialNumber();
    void requestXCal();
    void requestYCal();
    void requestZCal();
    void requestMagCal();
    void sendMagCal(const Eigen::Vector3f &hardIronOffset, const Eigen::Matrix3f &softIronMatrix);

    FanetPlusInterface &fanetPlusInterface();

signals:
    void batterySnapshotChanged(); // re-read batterySnapshot(); no retained payload
    void gpioPressed(int button);
    void gpioLongPressed(int button);
    void gpioDown(int button);
    void gpioReleased(int button);
    void gpioRepeatedPressed(int button);
    void recordingStopFailed();

private slots:
    void doTakeoff();
    void doLand();
    void varioDataReceived(QString msg);
};

#endif // HARDWAREMANAGER_H
