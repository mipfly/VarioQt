#include "Application/FlightModelBindings.h"
#include "Hardware/ButtonInputTrace.h"
#include "Avionics/FlightDataRouter.h"
#include "Avionics/FlightSourceStateReset.h"
#include "Avionics/FlightDataSession.h"
#include "Application/TakeoffLocationService.h"
#include "HardwareManager.h"
#include "Avionics/SourceTransitionCoordinator.h"
#include <QDateTime>

#include "MipFlyOne.h"
#include "Threads/Fb2SPIThread.h"
#include "Nmea/NmeaParserManager.h"
#include "Hardware/SysGpio.h"
#include "Avionics/AircraftManager.h"
#include "Avionics/PpgManager.h"
#include "Avionics/VarioAverageManager.h"
#include "Avionics/GlideManager.h"
#include "Avionics/GroundSpeedAverage.h"
#include "Hardware/TimeManager.h"
#include "Sound/SoundManager.h"
#include "IGC/Igc.h"
#include "Avionics/FlightLogManager.h"
#include "Airspace/AirspaceManager.h"
#include "Platforms/OneX/OneXLaunchProvenance.h"
#include "NavigationWaypoint/TaskManager.h"
#include "Connectivity/BtServerManager.h"
#include "Connectivity/Ble/BleUuids.h"
#include <Eigen/Geometry>
#include "Hardware/VarioPower.h"
#include "Hardware/BatteryRuntime.h"
#include "Ui/Warning.h"
#include "Application/VarioQSettings.h"
#include "DataSources/FanetPlusManager.h"


HardwareManager::HardwareManager(QObject *parent) : QObject(parent),
    btn1(MipFlyOne::GPIO1,1),
    btn2(MipFlyOne::GPIO2,2),
    btn3(MipFlyOne::GPIO3,3),
    btnPower(MipFlyOne::GPIO_POWER,4),
#ifdef VARIOQT_DOCSHOOTER
    mRawWebReplay("resources/raw.log"),
#endif
    gpsServ("/tmp/MipFlyLoggerServerGPS"),
    varioServ("/tmp/MipFlyLoggerServerVario"),
    loggerServ("/tmp/MipFlyLoggerServerCmd")
{
    initializePlatformHardware();

    // External BLE serial sensors. Adding a peripheral is one addProfile() call
    // (id, advertised name, service UUID, notify characteristic). Scanning is
    // left off by default - call mBleCentral->start() to enable once validated
    // on the target hardware.
    mBleCentral = BleCentralHub::fab(parent);
    if(mBleCentral != nullptr)
    {
        mBleCentral->addProfile({"speed",     "MFSpeed",   QBluetoothUuid(QString(BleUuids::HM_SERVICE)), QBluetoothUuid()});
        mBleCentral->addProfile({"prometeus", "Prometeus", QBluetoothUuid(QString(BleUuids::HM_SERVICE)), QBluetoothUuid()});
        //mBleCentral->start();
    }


    //connect InputThread signals to HM signals===================================================
    connect(&inputThread,
            &InputThread::pressed,
            this,
            ONEX_INPUT_FORWARD(&HardwareManager::gpioPressed,"evdev","Short"));
    connect(&inputThread,
            &InputThread::longPressed,
            this,
            ONEX_INPUT_FORWARD(&HardwareManager::gpioLongPressed,"evdev","Long"));

    /* Queued, exactly as the real buttons below are, and for the same reason:
       these are raised from a timer that polls the pins. A press can open a
       dialog, and a dialog runs its own event loop -- delivered directly, that
       loop would be nested inside the timer's own handler, and Qt will not
       re-enter a timer while its handler is still running. The poll would stop
       for as long as the dialog was up, so the dialog could never be answered
       or dismissed: it would simply be stuck. */
    //connect GpioEmulator signals to HM signals===================================================
    connect(&gpioEmulator,
            &GpioEmulator::gpioPressed,
            this,
            ONEX_INPUT_FORWARD(&HardwareManager::gpioPressed,"emulator","Short"), Qt::QueuedConnection);
    connect(&gpioEmulator,
            &GpioEmulator::gpioLongPressed,
            this,
            ONEX_INPUT_FORWARD(&HardwareManager::gpioLongPressed,"emulator","Long"), Qt::QueuedConnection);
    connect(&gpioEmulator,
            &GpioEmulator::gpioRepeatPressed,
            this,
            ONEX_INPUT_FORWARD(&HardwareManager::gpioRepeatedPressed,"emulator","Repeat"), Qt::QueuedConnection);

    // Complete physical edge stream for DEMO. Existing short/long timing is unchanged.
    for (SysGpio *button : {&btn1, &btn2, &btn3}) {
        connect(button,&SysGpio::gpioDown,this,ONEX_INPUT_FORWARD(&HardwareManager::gpioDown,"sysgpio","Down"),Qt::QueuedConnection);
        connect(button,&SysGpio::gpioReleased,this,ONEX_INPUT_FORWARD(&HardwareManager::gpioReleased,"sysgpio","Released"),Qt::QueuedConnection);
    }
    //connect SysGpio signals to HM signals========================================================
    connect(&btn1,
            &SysGpio::gpioPressed,
            this,
            ONEX_INPUT_FORWARD(&HardwareManager::gpioPressed,"sysgpio","Short"),Qt::QueuedConnection);
    connect(&btn1,
            &SysGpio::gpioLongPressed,
            this,
            ONEX_INPUT_FORWARD(&HardwareManager::gpioLongPressed,"sysgpio","Long"),Qt::QueuedConnection);
    connect(&btn1,
            &SysGpio::gpioRepeatPressed,
            this,
            ONEX_INPUT_FORWARD(&HardwareManager::gpioRepeatedPressed,"sysgpio","Repeat"),Qt::QueuedConnection);

    connect(&btn2,
            &SysGpio::gpioPressed,
            this,
            ONEX_INPUT_FORWARD(&HardwareManager::gpioPressed,"sysgpio","Short"),Qt::QueuedConnection);
    connect(&btn2,
            &SysGpio::gpioLongPressed,
            this,
            ONEX_INPUT_FORWARD(&HardwareManager::gpioLongPressed,"sysgpio","Long"),Qt::QueuedConnection);
    connect(&btn2,
            &SysGpio::gpioRepeatPressed,
            this,
            ONEX_INPUT_FORWARD(&HardwareManager::gpioRepeatedPressed,"sysgpio","Repeat"),Qt::QueuedConnection);

    connect(&btn3,
            &SysGpio::gpioPressed,
            this,
            ONEX_INPUT_FORWARD(&HardwareManager::gpioPressed,"sysgpio","Short"),Qt::QueuedConnection);
    connect(&btn3,
            &SysGpio::gpioLongPressed,
            this,
            ONEX_INPUT_FORWARD(&HardwareManager::gpioLongPressed,"sysgpio","Long"),Qt::QueuedConnection);
    connect(&btn3,
            &SysGpio::gpioRepeatPressed,
            this,
            ONEX_INPUT_FORWARD(&HardwareManager::gpioRepeatedPressed,"sysgpio","Repeat"),Qt::QueuedConnection);

    connect(&btnPower,
            &SysGpio::gpioPressed,
            this,
            ONEX_INPUT_FORWARD(&HardwareManager::gpioPressed,"sysgpio","Short"),Qt::QueuedConnection);
    connect(&btnPower,
            &SysGpio::gpioLongPressed,
            this,
            ONEX_INPUT_FORWARD(&HardwareManager::gpioLongPressed,"sysgpio","Long"),Qt::QueuedConnection);
    connect(&btnPower,
            &SysGpio::gpioDown,
            this,
            ONEX_INPUT_FORWARD(&HardwareManager::gpioDown,"sysgpio","Down"),Qt::QueuedConnection);


    //connect localServer signals to parser========================================================
    connect(&gpsServ,
            &LocalServerConnection::acquisitionReady,
            &NmeaParserManager::instance().parser,
            &NmeaParser::parseAcquisition, Qt::DirectConnection);
    connect(&gpsServ,
            &LocalServerConnection::linkLost,
            &NmeaParserManager::instance().parser,
            &NmeaParser::navigationLinkLost, Qt::DirectConnection);
    connect(&varioServ,
            &LocalServerConnection::acquisitionReady,
            &NmeaParserManager::instance().parser,
            &NmeaParser::parseAcquisition, Qt::DirectConnection);

#ifdef VARIOQT_DOCSHOOTER
    // Explicit developer tool only. Still classified LIVE, never production IGC.
    connect(&mRawWebReplay, &RawWebReplay::logLine,
            &NmeaParserManager::instance().parser, &NmeaParser::parseMessage);
#endif

    connect(&varioServ,
            &LocalServerConnection::dataReady,
            this,
            &HardwareManager::varioDataReceived);

    //ADS-L: feed the vario board's ESP32 our fix, take its traffic==============================
    /* Straight from the GNSS socket, not from the parser: replays push data
       through the parser too, and a replayed position must never be
       broadcast. LocalReplay deactivates gpsServ, which stops this as well. */
    mAdslTransmit = VarioQSettings().value("Adsl/Transmit", false).toBool();
    // Until FANET had its own switch, the ADS-L one covered both.
    mFanetTransmit = VarioQSettings().value("Fanet/Transmit", mAdslTransmit).toBool();
    mRadioReceive = VarioQSettings().value("Radio/Receive", true).toBool();
    sendRadioConfig();
    connect(&gpsServ,
            &LocalServerConnection::dataReady,
            this,
            &HardwareManager::forwardGpsToVario);
    connect(&varioServ,
            &LocalServerConnection::dataReady,
            this,
            &HardwareManager::logAdsl);
    connect(&varioServ,
            &LocalServerConnection::dataReady,
            this,
            &HardwareManager::logSensors);

    /* Bench hook: the vario socket takes a single client (VarioQt), so
       commands for the ESP32 cannot be injected from a shell directly.
       Instead, $ST... lines written to /tmp/varioqt.cmd are sent on and the
       file removed, e.g.  echo '$STRAW,30' > /tmp/varioqt.cmd  */
    connect(&mCommandFileTimer, &QTimer::timeout, this, &HardwareManager::pollCommandFile);
    mCommandFileTimer.start(1000);
    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::fanetTrafficReceived,
            this,
            [](const FanetPlusCraft &craft){ FanetPlusManager::instance().processCraft(craft); });
    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::fanetNameReceived,
            this,
            [](quint32 address, const QString &name){
                FanetPlusManager::instance().processName(FanetPlusCraft::AddrFanet, address, name);
            });
    sendPilotName();
    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::adslTrafficReceived,
            this,
            [](const FanetPlusCraft &craft){ FanetPlusManager::instance().processCraft(craft); });

    //route external BLE serial lines into the NMEA parser========================================
    if(mBleCentral != nullptr)
    {
        NmeaParser *parser = &NmeaParserManager::instance().parser;
        connect(mBleCentral, &BleCentralHub::acquisitionReady, parser,
                [parser](const QString &, FlightAcquisitionItem item){
                    item.channel = FlightIngress::External;
                    parser->parseAcquisition(item);
                }, Qt::DirectConnection);
    }

    //connect parser signals=======================================================================
    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::btFuelCountReceived,
            &PpgManager::instance().ppg,
            &Ppg::setFuelCount);

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::btFuelCapacytiReceived,
            &PpgManager::instance().ppg,
            &Ppg::setCapacitiveNow);

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::btFuelResetButtonIndexReceived,
            &PpgManager::instance(),
            &PpgManager::setFuelButtonIndex);

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::btRpmReceived,
            &PpgManager::instance().ppg,
            &Ppg::setRpm);

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::btFuelConsumptionReceived,
            &PpgManager::instance().ppg,
            &Ppg::setFuelConsumption);

    FlightModelBindings::installAircraftBindings();
    connect(&FlightDataRouter::instance(),
            &FlightDataRouter::fixDateTimeStrReceived,
            &TimeManager::instance(),
            &TimeManager::setFixDateTimeStr, Qt::DirectConnection);

    /* FLARM needs UTC and the geoid separation alongside the position, and both
       have to come from the GNSS sentences rather than the system clock -- the
       module matches them against the time pulse wired to it. */
    connect(&FlightDataRouter::instance(),
            &FlightDataRouter::fixDateTimeStrReceived,
            &mFanetPlusInterface,
            &FanetPlusInterface::setGpsDateTimeStr, Qt::DirectConnection);

    connect(&FlightDataRouter::instance(),
            &FlightDataRouter::fixGeoidSeparationReceived,
            &mFanetPlusInterface,
            &FanetPlusInterface::setGeoidSeparation, Qt::DirectConnection);

    mBatteryRuntime.reset(new BatteryRuntime(NmeaParserManager::instance().parser,
                                             FlightDataRouter::instance()));
    connect(mBatteryRuntime.get(), &BatteryRuntime::batterySnapshotChanged,
            this, &HardwareManager::batterySnapshotChanged);

    //connect $GBAT battery signals to VarioPower====================================================
    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::batteryVoltageReceived,
            [](int32_t v){ VarioPower::setNmeaBatteryVoltage(v); });

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::batteryLevelReceived,
            [](int16_t l){ VarioPower::setNmeaBatteryLevel(l); });

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::batteryChargingReceived,
            [](bool c){ VarioPower::setNmeaBatteryCharging(c); });

    //connect aircraft signals to sound engine=====================================================
    connect(&AircraftManager::instance().aircraft,
            &Aircraft::cmpsChanged,
            &SoundManager::instance(),
            &SoundManager::setCmps
            );

    connect(&AircraftManager::instance().aircraft.airSpeed,
            &AirSpeed::tasReceived,
            &SoundManager::instance(),
            &SoundManager::setTas
            );

    connect(&AircraftManager::instance().takeoffDetect,
            &TakeoffDetect::takeoff,
            &SoundManager::instance(),
            &SoundManager::takeOff);

    connect(&AircraftManager::instance().takeoffDetect,
            &TakeoffDetect::landed,
            &SoundManager::instance(),
            &SoundManager::land);

    FlightModelBindings::installNavigationBindings();
    connect(&gpsServ,
            &LocalServerConnection::dataReady,
            &mRawLogger,
            &RawLogger::doMessageLog);
    connect(&varioServ,
            &LocalServerConnection::dataReady,
            &mRawLogger,
            &RawLogger::doMessageLog);
    if(mBleCentral != nullptr)
    {
        RawLogger *logger = &mRawLogger;
        connect(mBleCentral, &BleCentralHub::lineReceived, logger,
                [logger](const QString &id, const QString &line){
                    if(id == "prometeus") logger->doMessageLog(line);
                });
    }


    if(BtServerManager::instance().btServer!=nullptr)
    {
        connect(&NmeaParserManager::instance().parser,
                &NmeaParser::gpsMessageReceived,
                BtServerManager::instance().btServer,
                &BTServer::GPSNMEAReceived
                );
        connect(&FlightDataRouter::instance(),
                &FlightDataRouter::varioMslHeightChanged,
                BtServerManager::instance().btServer,
                &BTServer::setBaroHeight, Qt::DirectConnection);
        connect(&FlightDataRouter::instance(),
                &FlightDataRouter::varioVerticalSpeedChanged,
                BtServerManager::instance().btServer,
                &BTServer::setVspeed, Qt::DirectConnection);
        connect(&mFanetPlusInterface,
                &FanetPlusInterface::fanetMessageReceived,
                BtServerManager::instance().btServer,
                &BTServer::fanetMessageReceived
                );
    }

    auto &sourceRouter = FlightModelBindings::installSourceProcessingBindings();
    sourceRouter.registerResetParticipant("synchronous-model-subset", this,
            [this, &sourceRouter](FlightDataRouter::Token token) {
        resetSynchronousFlightSourceState();
        if (BtServerManager::instance().btServer)
            BtServerManager::instance().btServer->resetFlightTelemetry();
        mFanetPlusInterface.resetFlightTelemetry();
        // Only the existing synchronous subset. NOT worker/audio/BLE completion.
        sourceRouter.acknowledgeReset("synchronous-model-subset", token);
    });
    sourceRouter.requireResetParticipants({"parser-validity", "ground-speed-average",
        "synchronous-model-subset", "socket-ingress:/tmp/MipFlyLoggerServerGPS",
        "socket-ingress:/tmp/MipFlyLoggerServerVario", "socket-ingress:/tmp/MipFlyLoggerServerCmd"});
    if (mBleCentral) sourceRouter.requireResetParticipants({"ble-ingress"});
    GroundSpeedAverage::instance(); // mandatory registration independent of pages
    SourceTransitionCoordinator::instance();
    SoundManager::instance().bindDemoAudio(sourceRouter);
    connectTakeoffSignals();
    connectAirspaceThreadSignals();

    startPlatformInput();

    qDebug()<<"Request SN after 2000 msec...";
    QTimer::singleShot(2000, [=](){
        requestSerialNumber();
    });
}

/* Hand every pin the application drives back as a high-impedance input.

   Releasing a gpiod line leaves the pad exactly as it was configured, so without
   this every output stays asserted after the process exits, with nothing left
   running to change it. The instrument is then powered down by hardware that
   watches lines the SoC drives, and a pin left asserted keeps it from acting -
   which locks the device on. */
void HardwareManager::releaseAllGpio()
{
    /* The display is left running. Its pins reach nothing but the panel, and
       stopping it here would blank the screen while the pilot is still being
       told the instrument is powering off. main() stops the thread once the
       event loop returns. */
    mFanetPlusInterface.releasePins();

    btn1.deassert();
    btn2.deassert();
    btn3.deassert();
    btnPower.deassert();
}

BatteryProvider::Snapshot HardwareManager::batterySnapshot() const
{
    return mBatteryRuntime ? mBatteryRuntime->snapshot() : BatteryProvider::Snapshot();
}

HardwareManager::~HardwareManager()
{
    mBatteryRuntime.reset(); // retire battery callbacks before other runtime teardown
    inputThread.stop();
    inputThread.wait();
#ifdef __ARMEL__
    fbThread.stop();
    fbThread.wait();
#endif
}

void HardwareManager::connectTakeoffSignals()
{
    connect(&AircraftManager::instance().takeoffDetect,
            &TakeoffDetect::takeoff,
            this,
            &HardwareManager::doTakeoff);

    connect(&AircraftManager::instance().takeoffDetect,
            &TakeoffDetect::landed,
            this,
            &HardwareManager::doLand);
}

void HardwareManager::connectAirspaceThreadSignals()
{
    auto &airspace = AirspaceManager::instance().airspaceThread;
    auto &router = FlightDataRouter::instance();
    auto &detector = AircraftManager::instance().takeoffDetect;
#ifdef __ARMEL__
    airspace.initializeGroundEligibility(OneX::launchProvenance() == OneX::LaunchProvenance::InitialBootLaunch);
#else
    airspace.initializeGroundEligibility(false);
#endif
    airspace.bindNavigation(router, NmeaParserManager::instance().parser);
    connect(&detector, &TakeoffDetect::takeoffCandidate, &airspace, &AirSpaceThread::groundCandidateRevoked);
    connect(&detector, &TakeoffDetect::takeoff, &airspace, &AirSpaceThread::flightConfirmed);
    connect(&detector, &TakeoffDetect::landed, &airspace, &AirSpaceThread::groundCandidateRevoked);
    connect(&detector, &TakeoffDetect::automaticLandingCompleted, &airspace, [&airspace, &router] {
        using F = FlightDataRouter::Field;
        airspace.automaticGroundConfirmed(router.available(F::Fix) && router.available(F::GroundSpeed)
                                         && router.available(F::VerticalSpeed));
    });
    connect(&router, &FlightDataRouter::sourceFieldUnavailable, &airspace, [&airspace](int field) {
        using F = FlightDataRouter::Field;
        if (field == int(F::GroundSpeed) || field == int(F::VerticalSpeed))
            airspace.groundInputsLost();
    });
    connect(&varioServ, &LocalServerConnection::linkLost, &airspace, &AirSpaceThread::barometricLinkLost,
            Qt::DirectConnection);
}

FanetPlusInterface& HardwareManager::fanetPlusInterface()
{
    return mFanetPlusInterface;
}

void HardwareManager::setAdslTransmit(bool enabled)
{
    mAdslTransmit = enabled;
    VarioQSettings().setValue("Adsl/Transmit", mAdslTransmit);
    sendRadioConfig();
}

void HardwareManager::setFanetTransmit(bool enabled)
{
    mFanetTransmit = enabled;
    VarioQSettings().setValue("Fanet/Transmit", mFanetTransmit);
    sendRadioConfig();
}

void HardwareManager::setRadioReceive(bool enabled)
{
    mRadioReceive = enabled;
    VarioQSettings().setValue("Radio/Receive", mRadioReceive);
    sendRadioConfig();
}

void HardwareManager::sendRadioConfig()
{
    sendVarioCommand(QString("$STTX,%1,%2").arg(mAdslTransmit ? 1 : 0).arg(mFanetTransmit ? 1 : 0));
    sendVarioCommand(QString("$STRX,%1").arg(mRadioReceive ? 1 : 0));
}

QString HardwareManager::fanetName() const
{
    return VarioQSettings().value("Fanet/Name", "").toString();
}

void HardwareManager::setFanetName(const QString &name)
{
    VarioQSettings().setValue("Fanet/Name", name.trimmed());
    sendPilotName();
}

void HardwareManager::sendPilotName()
{
    // Printable ASCII only, without the NMEA delimiters, at most 32 chars.
    QString name;
    for(const QChar c : fanetName().trimmed())
    {
        if(c.unicode() < 0x20 || c.unicode() > 0x7E) continue;
        name += (c == ',' || c == '*' || c == '$') ? QChar('_') : c;
    }
    name = name.left(32);
    if(name.isEmpty())
        return;
    varioServ.sendMessage(QString("\r$STNAME,%1\r\n").arg(name).toLatin1());
}

void HardwareManager::startSensorDump(int seconds)
{
    sendVarioCommand(QString("$STRAW,%1").arg(seconds));
}

void HardwareManager::sendVarioCommand(const QString &command)
{
    // The leading \r ends any partial line on the ESP32 side; it discards it.
    varioServ.sendMessage(("\r" + command + "\r\n").toLatin1());
}

void HardwareManager::pollCommandFile()
{
    QFile cmd("/tmp/varioqt.cmd");
    if(!cmd.exists() || !cmd.open(QFile::ReadOnly | QFile::Text))
        return;
    const QStringList lines = QString::fromLatin1(cmd.readAll()).split('\n');
    cmd.close();
    cmd.remove();
    for(const QString &raw : lines)
    {
        const QString line = raw.trimmed();
        if(line.startsWith("$ST"))
            varioServ.sendMessage(("\r" + line + "\r\n").toLatin1());
    }
}

/* $PRAW lines (raw sensor dump) and $PCAL lines (IMU calibration) go to sensors.log next to the binary with
   the SOM's UTC time. Truncated on start and past 4 MB: a 600 s dump at
   10 lines/s is about 1 MB. */
void HardwareManager::logSensors(QString msg)
{
    if(!msg.startsWith("$PRAW") && !msg.startsWith("$PCAL"))
        return;
    if(!mSensorLog.isOpen() || mSensorLog.size() > 4*1024*1024)
    {
        mSensorLog.close();
        mSensorLog.setFileName("sensors.log");
        mSensorLog.open(QFile::WriteOnly | QFile::Truncate | QFile::Text);
    }
    if(mSensorLog.isOpen())
    {
        mSensorLog.write((QDateTime::currentDateTimeUtc().toString("hh:mm:ss.zzz ")
                          + msg.trimmed() + "\n").toLatin1());
        mSensorLog.flush();
    }
}

/* Every $PADSL line from the ESP32 goes to adsl.log next to the binary,
   stamped with the SOM's clock, so bench tests can be read back over ssh.
   Truncated on start and again past 2 MB. */
void HardwareManager::logAdsl(QString msg)
{
    if(!msg.startsWith("$PADSL") && !msg.startsWith("$PFNT"))
        return;
    const QString line = msg.trimmed();
    if(line.startsWith("$PADSL,I,") || line.startsWith("$PFNT,I,"))
    {
        mRadioStatusAge.start();
        emit radioStatusUpdated();
    }
    if(line.startsWith("$PFNT,I,"))
        sendRadioConfig();
    if(line.startsWith("$PADSL,I,"))
    {
        mAdslStatus = line;
        /* "$PADSL","I" + 14 fields on old firmware (16 tokens); new firmware
           appends <adsl_tx>,<fanet_tx>,<rx> as tokens 16-18. */
        const QStringList t = line.left(line.lastIndexOf('*')).split(",");
        mBoardSwitchesKnown = t.count() >= 19;
        if(mBoardSwitchesKnown)
        {
            mBoardAdslTx = t.at(16) == "1";
            mBoardFanetTx = t.at(17) == "1";
            mBoardRx = t.at(18) == "1";
        }
    }
    if(line.startsWith("$PFNT,I,"))
    {
        mFanetStatus = line;
        /* $PFNT,I,<addr>,<name_set>,... -- the board may have booted after
           us, or been reflashed with an empty NVS: send the name again. The
           line comes every 10 s, which bounds the retry rate. */
        const QStringList tokens = line.split(",");
        if(tokens.count() > 3 && tokens.at(3) == "0")
            sendPilotName();
    }

    if(!mAdslLog.isOpen() || mAdslLog.size() > 2*1024*1024)
    {
        mAdslLog.close();
        mAdslLog.setFileName("adsl.log");
        mAdslLog.open(QFile::WriteOnly | QFile::Truncate | QFile::Text);
    }
    if(mAdslLog.isOpen())
    {
        mAdslLog.write((QDateTime::currentDateTimeUtc().toString("hh:mm:ss.zzz ")
                        + line + "\n").toLatin1());
        mAdslLog.flush();
    }
}

/* The ESP32 wants RMC and GGA unchanged, one line at a time, within ~300 ms
   of the fix's UTC second (ADS-L's 500 ms data-age limit), with GGA's geoid
   separation present. It stops transmitting 3 s after the last fix. */
void HardwareManager::forwardGpsToVario(QString msg)
{
    /* Without a fix the board transmits nothing, so this is also the off
       switch for firmware that predates $STTX. */
    if(!mAdslTransmit && !mFanetTransmit)
        return;
    if(!msg.startsWith("$GNRMC") && !msg.startsWith("$GNGGA")
            && !msg.startsWith("$GPRMC") && !msg.startsWith("$GPGGA"))
        return;
    varioServ.sendMessage(msg.trimmed().toLatin1() + "\r\n");
}


LocalServerConnection::CommandResult HardwareManager::enableReceive()
{
    const auto result = loggerServ.sendCommand("$CRECEN\r\n");
    qDebug() << "$CRECEN\r\n" << "written=" << (result == LocalServerConnection::CommandResult::Written);
    return result;
}

LocalServerConnection::CommandResult HardwareManager::disableReceive()
{
    const auto result = loggerServ.sendCommand("$CRECDIS\r\n");
    qDebug() << "$CRECDIS\r\n" << "written=" << (result == LocalServerConnection::CommandResult::Written);
    return result;
}

void HardwareManager::startRec(QString igcName)
{
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
    if (igcName.isEmpty()) return;
    QString msg = "$STARTREC,flights/"+igcName+"\r\n";
    FlightDataSession::instance().noteRecordingRequested();
    const auto startResult = loggerServ.sendCommand(msg.toLocal8Bit());
    if (startResult == LocalServerConnection::CommandResult::NotConnected)
        FlightDataSession::instance().noteStopRecordingRequested(); // nothing was sent
    reportRecordingCommand("STARTREC", startResult);
    qDebug()<<msg;
}

bool HardwareManager::stopRec()
{
    if (!FlightDataSession::instance().allowsFlightSideEffects()) {
        mLastStopRecordingDispatched = false;
        return false;
    }
    FlightDataSession::instance().noteStopRecordingRequested();
    const auto result = loggerServ.sendCommand("$STOPREC\r\n");
    const bool sent = result == LocalServerConnection::CommandResult::Written;
    mLastStopRecordingDispatched = sent;
    qDebug() << "$STOPREC\r\n" << "dispatched=" << sent;
    if (result == LocalServerConnection::CommandResult::NotConnected)
        FlightDataSession::instance().noteRecordingRequested(); // the logger was not told to stop
    reportRecordingCommand("STOPREC", result);
    if (!sent) {
        emit recordingStopFailed();
    }
    return sent;
}

void HardwareManager::reportRecordingCommand(const char *command, LocalServerConnection::CommandResult result)
{
    if (result == LocalServerConnection::CommandResult::Written) return;
    const bool uncertain = result == LocalServerConnection::CommandResult::Uncertain;
    qWarning() << "Recording command" << command
               << (uncertain ? "transmission uncertain" : "not sent: logger command socket unavailable");
#ifndef VARIOQT_DESKTOP
    const bool start = qstrcmp(command, "STARTREC") == 0;
    Warning::showWarning(start ? tr("REC START") : tr("REC STOP"),
                         uncertain ? tr("Command uncertain") : tr("Command not sent"), 5);
#endif
}

void HardwareManager::requestSerialNumber()
{
    varioServ.sendMessage("\r$STOM,1\r\n");
    qDebug()<<"$STOM,1\n";
    QThread::usleep(20000);
    varioServ.sendMessage("\r$STID,1\r\n");
    qDebug()<<"$STID,1\n";
    varioServ.sendMessage("\r$STOM,0\r\n");
    qDebug()<<"$STOM,0\n";
}

void HardwareManager::requestMagCal()
{
    varioServ.sendMessage("\r$STOM,1\r\n");
    qDebug()<<"$STOM,1\n";
    QThread::usleep(20000);
    varioServ.sendMessage("\r$MAGCALR,600\r\n");
    qDebug()<<"$STID,1\n";
    varioServ.sendMessage("\r$STOM,0\r\n");
    qDebug()<<"$STOM,0\n";
}

void HardwareManager::sendMagCal(const Eigen::Vector3f &hardIronOffset, const Eigen::Matrix3f &softIronMatrix)
{
    varioServ.sendMessage("\r$STOM,1\r\n");
    qDebug()<<"$STOM,1\n";
    QThread::usleep(20000);
    // Prepare the NMEA message
    QString message = "$MAGCALS,";

    // Append hard iron offset values
    message += QString::number(hardIronOffset.x(), 'f', 6) + ",";
    message += QString::number(hardIronOffset.y(), 'f', 6) + ",";
    message += QString::number(hardIronOffset.z(), 'f', 6) + ",";

    // Append soft iron matrix values
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            message += QString::number(softIronMatrix(i, j), 'f', 6) + ",";
        }
    }

    // Remove the last comma
    message.chop(1);

    // Add a checksum
    quint8 checksum = 0;
    for (int i = 1; i < message.length(); ++i) {
        checksum ^= message.at(i).toLatin1();
    }

    message += QString::asprintf("*%02X", checksum);
    message = "\r"+ message + "\r\n";

    // Send the message
    QByteArray br = message.toUtf8();
    qDebug()<<br;
    varioServ.sendMessage(br);

    varioServ.sendMessage("\r$STOM,0\r\n");
    qDebug()<<"$STOM,0\n";
}

void HardwareManager::doTakeoff()
{
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
#ifdef USE_MIPFLY_LOGGER
    qDebug()<<"START RECORDING USING MIPFLY_LOGGER";
    Igc igc;
    const auto &aircraft = AircraftManager::instance().aircraft;
    TakeoffIdentification::PositionEvidence position;
    position.coordinate = aircraft.coord();
    position.coordinateAvailable = aircraft.legacyFlightOutputsAllowed()
            && aircraft.available(FlightDataRouter::Field::Coordinate);
    position.fixAvailable = FlightDataRouter::instance().available(FlightDataRouter::Field::Fix);
    const auto location = TakeoffLocationService::instance().resolve(position,
        [](const Coord &coordinate) {
            return TaskManager::instance().findNearestWp(coordinate);
        });
    QString locName = location.status == TakeoffIdentification::MatchStatus::Matched
            ? location.name : QStringLiteral("NO-LOCATION");
    if (location.source == TakeoffIdentification::MatchSource::Legacy && locName == "No-Location")
        locName = "NO-LOCATION";
    auto diagnostic = location.catalogueStatus == TakeoffCatalogue::Status::Uninitialized
            ? qWarning() : qDebug();
    diagnostic << "Takeoff location" << int(location.catalogueStatus)
               << "result" << int(location.status) << "source" << int(location.source)
               << "index" << location.index << "meters" << location.distanceMeters;
    igc.setLocationName(locName);
    QString igcName = igc.createNewFile(NmeaParserManager::instance().gpsHdop());
    igc.closeFile();
    if (igcName.isEmpty()) {
        qWarning() << "IGC creation failed; recording and live summary not started";
        return;
    }
    // The allocated IGC path is the only production summary naming authority.
    FlightLogManager::instance().flightLog.startLogging("flights/" + igcName);
    startRec(igcName);
#endif
}

void HardwareManager::doLand()
{
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
#ifdef USE_MIPFLY_LOGGER
    qDebug()<<"STOP RECORDING USING MIPFLY_LOGGER";
    if (!stopRec()) {
        qWarning() << "MipFlyLogger unavailable during landing; STOPREC not sent";
    }
#endif
}

void HardwareManager::varioDataReceived(QString msg)
{
    Q_UNUSED(msg)
#ifdef __ARMEL__
    fbThread.forceUpdate();
#endif
}
