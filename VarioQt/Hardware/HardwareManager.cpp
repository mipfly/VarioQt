#include "HardwareManager.h"

#include "MipFlyOne.h"
#include "Threads/Fb2SPIThread.h"
#include "Nmea/NmeaParserManager.h"
#include "Hardware/SysGpio.h"
#include "Avionics/AircraftManager.h"
#include "Avionics/TermalingDetectorManager.h"
#include "Avionics/PpgManager.h"
#include "Avionics/VarioAverageManager.h"
#include "Avionics/GlideManager.h"
#include "Hardware/TimeManager.h"
#include "Sound/SoundManager.h"
#include "IGC/Igc.h"
#include "Airspace/AirspaceManager.h"
#include "LK8000OLC/OlcManager.h"
#include "NavigationWaypoint/TaskManager.h"
#include "Connectivity/BtServerManager.h"
#include "Connectivity/Ble/BleUuids.h"
#include <Eigen/Geometry>
#include "Hardware/VarioPower.h"


HardwareManager::HardwareManager(QObject *parent) : QObject(parent),
    btn1(MipFlyOne::GPIO1,1),
    btn2(MipFlyOne::GPIO2,2),
    btn3(MipFlyOne::GPIO3,3),
    btnPower(MipFlyOne::GPIO_POWER,4),
    mRawWebReplay("resources/raw.log"),
    gpsServ("/tmp/MipFlyLoggerServerGPS"),
    varioServ("/tmp/MipFlyLoggerServerVario"),
    loggerServ("/tmp/MipFlyLoggerServerCmd")
{
#ifdef __ARMEL__
    btn1.setDirection(SysGpio::PinDirection::Input);
    btn2.setDirection(SysGpio::PinDirection::Input);
    btn3.setDirection(SysGpio::PinDirection::Input);
    btnPower.setDirection(SysGpio::PinDirection::Input);

    btn1.setLongPressTimeout(300,25);
    btn2.setLongPressTimeout(300,25);
    btn3.setLongPressTimeout(300,25);
    btnPower.setLongPressTimeout(250,50);
    fbThread.start();
#endif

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
            &HardwareManager::gpioPressed);
    connect(&inputThread,
            &InputThread::longPressed,
            this,
            &HardwareManager::gpioLongPressed);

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
            &HardwareManager::gpioPressed, Qt::QueuedConnection);
    connect(&gpioEmulator,
            &GpioEmulator::gpioLongPressed,
            this,
            &HardwareManager::gpioLongPressed, Qt::QueuedConnection);
    connect(&gpioEmulator,
            &GpioEmulator::gpioRepeatPressed,
            this,
            &HardwareManager::gpioRepeatedPressed, Qt::QueuedConnection);

    //connect SysGpio signals to HM signals========================================================
    connect(&btn1,
            &SysGpio::gpioPressed,
            this,
            &HardwareManager::gpioPressed,Qt::QueuedConnection);
    connect(&btn1,
            &SysGpio::gpioLongPressed,
            this,
            &HardwareManager::gpioLongPressed,Qt::QueuedConnection);
    connect(&btn1,
            &SysGpio::gpioRepeatPressed,
            this,
            &HardwareManager::gpioRepeatedPressed,Qt::QueuedConnection);

    connect(&btn2,
            &SysGpio::gpioPressed,
            this,
            &HardwareManager::gpioPressed,Qt::QueuedConnection);
    connect(&btn2,
            &SysGpio::gpioLongPressed,
            this,
            &HardwareManager::gpioLongPressed,Qt::QueuedConnection);
    connect(&btn2,
            &SysGpio::gpioRepeatPressed,
            this,
            &HardwareManager::gpioRepeatedPressed,Qt::QueuedConnection);

    connect(&btn3,
            &SysGpio::gpioPressed,
            this,
            &HardwareManager::gpioPressed,Qt::QueuedConnection);
    connect(&btn3,
            &SysGpio::gpioLongPressed,
            this,
            &HardwareManager::gpioLongPressed,Qt::QueuedConnection);
    connect(&btn3,
            &SysGpio::gpioRepeatPressed,
            this,
            &HardwareManager::gpioRepeatedPressed,Qt::QueuedConnection);

    connect(&btnPower,
            &SysGpio::gpioPressed,
            this,
            &HardwareManager::gpioPressed,Qt::QueuedConnection);
    connect(&btnPower,
            &SysGpio::gpioLongPressed,
            this,
            &HardwareManager::gpioLongPressed,Qt::QueuedConnection);
    connect(&btnPower,
            &SysGpio::gpioDown,
            this,
            &HardwareManager::gpioDown,Qt::QueuedConnection);


    //connect localServer signals to parser========================================================
    connect(&gpsServ,
            &LocalServerConnection::dataReady,
            &NmeaParserManager::instance().parser,
            &NmeaParser::parseMessage);
    connect(&varioServ,
            &LocalServerConnection::dataReady,
            &NmeaParserManager::instance().parser,
            &NmeaParser::parseMessage);

    connect(&mRawWebReplay,
            &RawWebReplay::logLine,
            &NmeaParserManager::instance().parser,
            &NmeaParser::parseMessage);

    connect(&varioServ,
            &LocalServerConnection::dataReady,
            this,
            &HardwareManager::varioDataReceived);

    //route external BLE serial lines into the NMEA parser========================================
    if(mBleCentral != nullptr)
    {
        NmeaParser *parser = &NmeaParserManager::instance().parser;
        connect(mBleCentral, &BleCentralHub::lineReceived, parser,
                [parser](const QString &, const QString &line){ parser->parseMessage(line); });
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

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::varioDinamicPressureChanged,
            &AircraftManager::instance().aircraft.airSpeed,
            &AirSpeed::dinamicPressureReceived);

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::fixSpeedReceived,
            &AircraftManager::instance().aircraft,
            &Aircraft::setSpeed);

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::varioVerticalSpeedChanged,
            &AircraftManager::instance().aircraft,
            &Aircraft::setVerticalSpeed);

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::fixSpeedCourseReceived,
            &AircraftManager::instance().aircraft,
            &Aircraft::speedCourseChanged
            );

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::fixCourseReceived,
            &AircraftManager::instance().aircraft,
            &Aircraft::setCourse
            );

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::fixHeightReceived,
            &AircraftManager::instance().aircraft,
            &Aircraft::setGpsHeight
            );

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::varioMslHeightChanged,
            &AircraftManager::instance().aircraft,
            &Aircraft::setMslHeight
            );

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::varioVerticalSpeedChanged,
            &VarioAverageManager::instance(),
            &VarioAverageManager::pushValue
            );

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::varioVerticalSpeedChanged,
            &GlideManager::instance(),
            &GlideManager::setVerticalSpeed
            );

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::fixSpeedReceived,
            &GlideManager::instance(),
            &GlideManager::setSpeed
            );

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::fixCoordonateReceived,
            &AircraftManager::instance().aircraft,
            &Aircraft::setCoord
            );

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::fixDateTimeStrReceived,
            &TimeManager::instance(),
            &TimeManager::setFixDateTimeStr
            );

    /* FLARM needs UTC and the geoid separation alongside the position, and both
       have to come from the GNSS sentences rather than the system clock -- the
       module matches them against the time pulse wired to it. */
    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::fixDateTimeStrReceived,
            &mFanetPlusInterface,
            &FanetPlusInterface::setGpsDateTimeStr
            );

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::fixGeoidSeparationReceived,
            &mFanetPlusInterface,
            &FanetPlusInterface::setGeoidSeparation
            );

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::fixCoordonateReceived,
            &AircraftManager::instance().flightTrail,
            &FlightTrail::pushPossition
            );

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::fixHeightReceived,
            &AircraftManager::instance().flightTrail,
            &FlightTrail::pushHeight
            );

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::varioVerticalSpeedChanged,
            &AircraftManager::instance().flightTrail,
            &FlightTrail::pushVerticalSpeed
            );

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

    //connect aircraft signals to termaling engine=====================================================
    connect(&AircraftManager::instance().aircraft,
            &Aircraft::courseChanged,
            &TermalingDetectorManager::instance(),
            &TermalingDetectorManager::doHeadingPush
            );

    //connect task and OLC signals ================================================================

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::fixCoordonateReceived,
            &OlcManager::instance().olc,
            &OLC::processGpsCoord
            );

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::fixCoordonateReceived,
            &TaskManager::instance().task,
            &Task::setCenter
            );

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::fixCourseReceived,
            &TaskManager::instance().task,
            &Task::setCourse
            );

    connect(&AircraftManager::instance().takeoffDetect,
            &TakeoffDetect::takeoff,
            &TaskManager::instance().task,
            &Task::doTakeoff);

    connect(&AircraftManager::instance().takeoffDetect,
            &TakeoffDetect::landed,
            &TaskManager::instance().task,
            &Task::doLand);

    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::fixCoordonateReceived,
            &TaskManager::instance().faiAssistCompute,
            &FaiAssistCompute::doPushTaskPoint
            );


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
        connect(&NmeaParserManager::instance().parser,
                &NmeaParser::varioMslHeightChanged,
                BtServerManager::instance().btServer,
                &BTServer::setBaroHeight
                );
        connect(&NmeaParserManager::instance().parser,
                &NmeaParser::varioVerticalSpeedChanged,
                BtServerManager::instance().btServer,
                &BTServer::setVspeed
                );
        connect(&mFanetPlusInterface,
                &FanetPlusInterface::fanetMessageReceived,
                BtServerManager::instance().btServer,
                &BTServer::fanetMessageReceived
                );
    }

    connectTakeoffSignals();
    connectAirspaceThreadSignals();

    inputThread.start();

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

HardwareManager::~HardwareManager()
{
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
    connect(&AircraftManager::instance().aircraft,
            &Aircraft::mslHeightChanged,
            &AirspaceManager::instance().airspaceThread,
            &AirSpaceThread::setAltitude
            );
    connect(&AircraftManager::instance().aircraft,
            &Aircraft::coordChanged,
            &AirspaceManager::instance().airspaceThread,
            &AirSpaceThread::setCenter
            );
}

FanetPlusInterface& HardwareManager::fanetPlusInterface()
{
    return mFanetPlusInterface;
}

void HardwareManager::enableReceive()
{
    loggerServ.sendMessage("$CRECEN\r\n");
    qDebug()<<"$CRECEN\r\n";
}

void HardwareManager::disableReceive()
{
    loggerServ.sendMessage("$CRECDIS\r\n");
    qDebug()<<"$CRECDIS\r\n";
}

void HardwareManager::startRec(QString igcName)
{
    QString msg = "$STARTREC,flights/"+igcName+"\r\n";
    loggerServ.sendMessage(msg.toLocal8Bit());
    qDebug()<<msg;
}

void HardwareManager::stopRec()
{
    loggerServ.sendMessage("$STOPREC\r\n");
    qDebug()<<"$STOPREC\r\n";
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

void HardwareManager::requestXCal()
{
    varioServ.sendMessage("\r$STOM,1\r\n");
    qDebug()<<"$STOM,1\n";
    QThread::usleep(20000);
    varioServ.sendMessage("\r$STXCAL,1\r\n");
    qDebug()<<"$STID,1\n";
    varioServ.sendMessage("\r$STOM,0\r\n");
    qDebug()<<"$STOM,0\n";
}

void HardwareManager::requestYCal()
{
    varioServ.sendMessage("\r$STOM,1\r\n");
    qDebug()<<"$STOM,1\n";
    QThread::usleep(20000);
    varioServ.sendMessage("\r$STYCAL,1\r\n");
    qDebug()<<"$STID,1\n";
    varioServ.sendMessage("\r$STOM,0\r\n");
    qDebug()<<"$STOM,0\n";
}

void HardwareManager::requestZCal()
{
    varioServ.sendMessage("\r$STOM,1\r\n");
    qDebug()<<"$STOM,1\n";
    QThread::usleep(20000);
    varioServ.sendMessage("\r$STZCAL,1\r\n");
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
#ifdef USE_MIPFLY_LOGGER
    qDebug()<<"START RECORDING USING MIPFLY_LOGGER";
    Igc igc;
    QString locName = TaskManager::instance().getNearestWpName();
    QString igcName = igc.createNewFile(NmeaParserManager::instance().gpsHdop());
    igc.closeFile();
    startRec(igcName);
#endif
}

void HardwareManager::doLand()
{
#ifdef USE_MIPFLY_LOGGER
    qDebug()<<"STOP RECORDING USING MIPFLY_LOGGER";
    stopRec();
#endif
}

void HardwareManager::varioDataReceived(QString msg)
{
    Q_UNUSED(msg)
#ifdef __ARMEL__
    fbThread.forceUpdate();
#endif
}
