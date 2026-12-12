#ifndef HARDWAREMANAGER_H
#define HARDWAREMANAGER_H

#include <QObject>
#include <memory>
#include "Hardware/BatteryProvider.h"
class BatteryRuntime;
#include <QFile>
#include <QTimer>
#include <QElapsedTimer>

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
    bool mAdslTransmit = false;
    bool mFanetTransmit = false;
    bool mRadioReceive = true;
    bool mBoardSwitchesKnown = false;
    bool mBoardAdslTx = false;
    bool mBoardFanetTx = false;
    bool mBoardRx = false;
    QFile mAdslLog;
    QFile mSensorLog;
    QTimer mCommandFileTimer;
    QString mAdslStatus;
    QString mFanetStatus;
    QElapsedTimer mRadioStatusAge;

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
    void requestMagCal();
    void sendMagCal(const Eigen::Vector3f &hardIronOffset, const Eigen::Matrix3f &softIronMatrix);

    FanetPlusInterface &fanetPlusInterface();

    /* ADS-L runs on the vario board's ESP32, which transmits whenever it is
       fed a current GNSS fix and receives regardless. Transmission is
       therefore switched by whether RMC/GGA are forwarded to it. */
    bool adslTransmit() const { return mAdslTransmit; }
    void setAdslTransmit(bool enabled);
    bool fanetTransmit() const { return mFanetTransmit; }
    void setFanetTransmit(bool enabled);
    bool radioReceive() const { return mRadioReceive; }
    void setRadioReceive(bool enabled);

    /* Tell the radio which of ADS-L / FANET to transmit and whether to
       receive: $STTX,<adsl>,<fanet> and $STRX,<0|1>. Sent at startup, on
       every change and with each of its status lines, so a board that
       rebooted or was reflashed picks the settings up within 10 s. */
    void sendRadioConfig();

    /* Switches the radio reports in effect (last three fields of $PADSL,I).
       Firmware older than $STTX/$STRX does not send them. */
    bool radioReportsSwitches() const { return mBoardSwitchesKnown; }
    bool boardAdslTransmit() const { return mBoardAdslTx; }
    bool boardFanetTransmit() const { return mBoardFanetTx; }
    bool boardReceive() const { return mBoardRx; }


    /* Ask the ESP32 for raw sensor lines ($PRAW) for the given time;
       0 stops. They are written to sensors.log. */
    void startSensorDump(int seconds);

    /* Send one command line (e.g. "$STCQ") to the vario board's ESP32. */
    void sendVarioCommand(const QString &command);

    /* Last $PADSL,I status line from the ESP32, empty until one arrives
       (older firmware never sends it). */
    QString adslStatus() const { return mAdslStatus; }

    /* Last $PFNT,I diagnostics line, empty until one arrives. */
    QString fanetStatus() const { return mFanetStatus; }

    /* The vario board's ADS-L/FANET radio sends a status line every 10 s;
       present means one arrived within the last 30 s. */
    bool radioPresent() const
    { return mRadioStatusAge.isValid() && mRadioStatusAge.elapsed() < 30000; }

    /* The name this unit advertises over FANET. Its own setting, separate
       from the task/IGC pilot name; empty means none is sent. */
    QString fanetName() const;
    void setFanetName(const QString &name);

    /* Send fanetName() to the vario board, which stores it and broadcasts
       it over FANET. Called at startup and whenever the name changes. */
    void sendPilotName();

signals:
    void batterySnapshotChanged(); // re-read batterySnapshot(); no retained payload
    void radioStatusUpdated();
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
    void forwardGpsToVario(QString msg);
    void logAdsl(QString msg);
    void logSensors(QString msg);
    void pollCommandFile();
};

#endif // HARDWAREMANAGER_H
