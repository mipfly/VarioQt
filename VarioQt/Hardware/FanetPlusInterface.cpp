#include "Avionics/FlightDataSession.h"
#include "FanetPlusInterface.h"
#include <QDebug>
#include <QThread>
#include <QFile>
#include "Application/VarioQSettings.h"
#include "Avionics/AircraftManager.h"
#include "DataSources/FanetPlusBinaryParser.h"
#include "DataSources/FanetPlusManager.h"
#include "Application/VarioQSettings.h"
#include "Connectivity/xmodem.h"

bool FanetPlusInterface::flarmDetected() const
{
    return mFlarmDetected;
}

bool FanetPlusInterface::enabled() const
{
    return mEnabled;
}

void FanetPlusInterface::setEnabled(bool enabled)
{
    mEnabled = enabled;
    VarioQSettings().setValue("FanetPlusInterface/Enabled",mEnabled);
    enableModuleIfRequired();
}

bool FanetPlusInterface::receiveEnabled() const
{
    return mReceiveEnabled;
}

void FanetPlusInterface::setReceiveEnabled(bool enabled)
{
    mReceiveEnabled = enabled;
    VarioQSettings().setValue("FanetPlusInterface/ReceiveEnabled",mReceiveEnabled);
    receiveEnable(mReceiveEnabled);
}

bool FanetPlusInterface::flarmEnabled() const
{
    return mFlarmEnabled;
}

void FanetPlusInterface::setFlarmEnabled(bool enabled)
{
    mFlarmEnabled = enabled;
    VarioQSettings().setValue("FanetPlusInterface/FlarmEnabled",mFlarmEnabled);
    flarmEnable(mFlarmEnabled);
}

QString FanetPlusInterface::id() const
{
    return mId;
}

QDate FanetPlusInterface::flarmExpiration() const
{
    return mFlarmExpiration;
}

void FanetPlusInterface::flash()
{
#ifdef VARIOQT_DESKTOP
    qWarning() << "FANET flashing unavailable on desktop";
    emit updateFinished();
#else
    XMODEM modem(&mSerial);
    qDebug()<<"Reset";
    mInhibitTransmit = true;
    mFlarmDetected = false;
    mReset.writePin(0);
    mSerial.flush();
    mSerial.readAll();
    QThread::usleep(200000);
    mReset.writePin(1);
    connect(&modem,&XMODEM::progress,this,&FanetPlusInterface::updateProgress);
    modem.sendFile("/mnt/mipfly/fanet.xlb");
    mInhibitTransmit = false;
    qDebug()<<"Finished update!";
    emit updateFinished();
#endif
}

FanetPlusInterface::FanetPlusInterface(QObject *parent) : QObject(parent),
    mPowerEn(SysGpio::PH,22,0,this),
    // FLARM_RESET is PD16 on this board -- gpio 112. Held low the module never
    // leaves reset, which reads from outside as no module being fitted at all.
    mReset(SysGpio::PD,16,0,this),
    mBootload(SysGpio::PI,0,0,this)
{
#ifdef __ARMEL__
    /* ttyS2 on this board: ttyS0 is the sensor MCU, ttyS1 the GNSS receiver and
       ttyS3 the console, and they are the only other UARTs the SoC brings out.
       The application speaks 115200; the bootloader underneath it uses 57600. */
    mSerial.setPortName("/dev/ttyS2");
#else
    mSerial.setPortName("/dev/ttyUSB0");
#endif
    mSerial.setBaudRate(QSerialPort::Baud115200);
    mSerial.setDataBits(QSerialPort::Data8);
    mSerial.setParity(QSerialPort::NoParity);
    mSerial.setStopBits(QSerialPort::OneStop);
    mSerial.setFlowControl(QSerialPort::NoFlowControl);
#ifndef VARIOQT_DESKTOP
    mSerial.open(QIODevice::ReadWrite);
#endif
    connect(&mSerial,SIGNAL(readyRead()),this,SLOT(dataReady()));

    mReset.setDirection(SysGpio::Output);
    mReset.writePin(0);

    mBootload.setDirection(SysGpio::Output);
    mBootload.writePin(0);

    mPowerEn.setDirection(SysGpio::Output);
    mPowerEn.writePin(0);

    mEnabled = VarioQSettings().value("FanetPlusInterface/Enabled",true).toBool();
    mReceiveEnabled = VarioQSettings().value("FanetPlusInterface/ReceiveEnabled",true).toBool();
    mFlarmEnabled = VarioQSettings().value("FanetPlusInterface/FlarmEnabled",true).toBool();

    enableModuleIfRequired();

#if !defined(__ARMEL__) && !defined(VARIOQT_DESKTOP)
    QTimer::singleShot(5000,[&]{
        querrySerialNumber();
        querryExpirationDate();
        configureAircraftType();
        receiveEnable(mReceiveEnabled);
        flarmEnable(mFlarmEnabled);
    });
#endif

    connect(&mRetransmitTimer,SIGNAL(timeout()),this,SLOT(retransmitTimerTick()));
    mRetransmitTimer.start(1000);
}

void FanetPlusInterface::querrySerialNumber()
{
    if(mInhibitTransmit)return;
    if(mSerial.isOpen())
    {
        mSerial.write("#FNA\n");
    }
}

void FanetPlusInterface::querryExpirationDate()
{
    if(mInhibitTransmit)return;

    if(mSerial.isOpen())
    {
        mSerial.write("#FAX\n");
    }
}

/* "#FNC airType,liveTracking[,groundType]". FLARM runs only for paraglider (1)
   and hangglider (2); any other type switches it off, so the type is sent
   explicitly rather than trusting what the module kept in its own storage. */
void FanetPlusInterface::configureAircraftType()
{
    if(mInhibitTransmit)return;

    if(mSerial.isOpen())
    {
        mSerial.write("#FNC 1,1\n");
    }
}

void FanetPlusInterface::flarmEnable(bool enable)
{
    if(mInhibitTransmit)return;

    if(mSerial.isOpen())
    {
        if(enable)
            mSerial.write("#FAP 1\n");
        else
            mSerial.write("#FAP 0\n");
    }
    else
    {
        qDebug()<<"Serial not open";
    }
}

void FanetPlusInterface::receiveEnable(bool enable)
{
    if(mInhibitTransmit)return;

    if(mSerial.isOpen())
    {
        /* "#DGP <powermode (0..1)>": powermode is the placeholder name in the
           specification, not a literal to send. */
        if(enable)
            mSerial.write("#DGP 1\n");
        else
            mSerial.write("#DGP 0\n");
    }
    else
    {
        qDebug()<<"Serial not open";
    }
}

void FanetPlusInterface::processFanetMessage(QString msg)
{
    if(!msg.startsWith("#"))
    {
        msg = msg.right(msg.count() - msg.indexOf("#"));
        qDebug()<<msg;
        if(!msg.startsWith("#"))return;
    }
    else
    {
        qDebug()<<msg;
    }
    msg.chop(1);
    QStringList tokens = msg.split(QRegExp("[, ]"));
    mFlarmDetected = true;
    if(tokens.count()>=2 && tokens.at(0)=="#FNR" && tokens.at(1).trimmed()=="OK")
    {
        mWaitForFNFOk = false;
    }
    if(tokens.count()>2 && tokens.at(0)=="#FNR" && tokens.at(1)=="MSG")
    {
        int msgCode = 0;
        msgCode = tokens.at(2).toInt();
        if(msgCode == 1)
        {
            qDebug()<<"Querry serial number";
            querrySerialNumber();
            querryExpirationDate();
            configureAircraftType();
            receiveEnable(mReceiveEnabled);
            flarmEnable(mFlarmEnabled);
            mFlarmDetected = true;
            emit statusUpdated();
        }
    }
    if(tokens.count()>7 && tokens.at(0)=="#FNF")
    {
        emit fanetMessageReceived(msg);
        FanetPlusBinaryParser binParser(tokens.at(7));
        if(tokens.at(5).toInt(nullptr,16) == FanetPlusBinaryParser::Tracking)
        {
            FanetPlusCraft craft;
            binParser.parseTrackingMessage(&craft);
            // FANET address: 8-bit manufacturer and 16-bit device id.
            craft.setSource(FanetPlusCraft::SourceFanet);
            craft.setAddress(FanetPlusCraft::AddrFanet,
                             (tokens.at(1).toUInt(nullptr,16) << 16)
                             | (tokens.at(2).toUInt(nullptr,16) & 0xFFFF));
            FanetPlusManager::instance().processCraft(craft);
        }
    }
    /* Traffic seen by the FLARM receiver. One message per received frame, so a
       target in range reports in roughly every five seconds; the module does
       not extrapolate between them. Horizon-only -- a plain FANET+ module
       beacons but never receives FLARM. */
    if(tokens.count()>9 && tokens.at(0)=="#FAO")
    {
        emit fanetMessageReceived(msg);

        FanetPlusCraft craft;
        craft.setSource(FanetPlusCraft::SourceFlarm);
        craft.setAddress(FanetPlusCraft::AddrFlarm, tokens.at(2).toUInt(nullptr,16));
        craft.setCoord(Coord(tokens.at(5).toDouble(),tokens.at(6).toDouble()));

        /* The module reports altitude against the WGS84 ellipsoid. The plot
           puts targets above or below us by mean-sea-level height, so convert
           with the separation from our own fix -- a target within radio range
           shares our geoid closely enough. */
        const float altitudeWgs84 = tokens.at(7).toFloat();
        craft.setGpsHeight(Height::fromMeters(altitudeWgs84));
        craft.setMslHeight(Height::fromMeters(
                               altitudeWgs84 - (mGeoidSeparationValid ? mGeoidSeparation : 0.0f)));

        craft.setSpeed(Speed(tokens.at(8).toFloat()));          // m/s
        craft.setVerticalSpeed(Speed(tokens.at(9).toFloat()));  // m/s

        // The track is optional: absent when the module could not derive one.
        if(tokens.count()>10)
            craft.setCourse(Angle::fromDegrees(tokens.at(10).toFloat()));

        FanetPlusManager::instance().processCraft(craft);
    }
    if(tokens.count()>2 && tokens.at(0)=="#FNA")
    {
        mId = tokens.at(2);
        qDebug()<<"Id received:"<<mId;
        emit statusUpdated();
    }
    if(tokens.count()>3 && tokens.at(0)=="#FAX")
    {
        int year = 1900 + tokens.at(1).toInt();
        int month = tokens.at(2).toInt() + 1;   // struct tm counts months 0-11
        int day = tokens.at(3).toInt();
        mFlarmExpiration.setDate(year,month,day);
        qDebug()<<"Expiration received:"<<mFlarmExpiration;
        emit statusUpdated();
    }
}

/* Stop driving reset, bootload and power-enable.

   These are outputs for as long as the application runs, and a gpiod line that
   is merely released keeps the pad driven, so on the way to power off they have
   to be handed back explicitly or the module stays held in whatever state the
   last write left it. */
void FanetPlusInterface::releasePins()
{
    mReset.deassert();
    mBootload.deassert();
    mPowerEn.deassert();
}

void FanetPlusInterface::enableModuleIfRequired()
{
    if(mInhibitTransmit)return;

    if(mEnabled)
    {
        mPowerEn.writePin(1);
        QThread::msleep(100);
        mReset.writePin(1);
    }
    else
    {
        mPowerEn.writePin(0);
    }
}

void FanetPlusInterface::dataReady()
{
    if(mInhibitTransmit)return;

    while(mSerial.canReadLine())
    {
        QString msg;
        msg = mSerial.readLine();
        //qDebug()<<"FANET+:"<<msg;
        processFanetMessage(msg);
    }
}

/* The state message is what keeps FLARM alive, and the module only accepts it
   as complete when it carries UTC and the geoid separation on top of the
   position -- see the Horizon integration manual and the FANET+ specification
   it builds on. A state without those is answered normally and then quietly
   ignored, which is what "no traffic ever appears" looks like from outside. */
void FanetPlusInterface::transmitStateData()
{
    if (!flightOutputAllowed()) return;
    if(mInhibitTransmit)return;

    if(mWaitForFNFOk)
    {
        mFlarmDetected = false;
        mWaitForFNFOk = false;
    }
    Aircraft *myCraft = &AircraftManager::instance().aircraft;
    if(mFlarmDetected)
    {
        if(!mGpsUtc.isValid() || !mGeoidSeparationValid)
            return;              // nothing worth sending yet

        const QDate fixDate = mGpsUtc.date();
        const QTime fixTime = mGpsUtc.time();

        QString msg = "#FNS ";
        /* Fixed notation on purpose: the default six significant digits would
           round a latitude like 47.182989 to 47.183, moving it a hundred
           metres. */
        msg+=""+QString::number(myCraft->coord().getLat().toDouble(),'f',6)+",";
        msg+=""+QString::number(myCraft->coord().getLon().toDouble(),'f',6)+",";
        /* GNSS altitude rather than the barometric one, so that it and the
           separation below come from the same GGA sentence -- the module adds
           them to reach the ellipsoidal height FLARM transmits. */
        msg+=""+QString::number(myCraft->gpsHeight().toMeters())+",";
        msg+=""+QString::number(myCraft->speed().toKilometersPerHour())+",";
        msg+=""+QString::number(myCraft->verticalSpeed().value(),'f',1)+",";
        msg+=""+QString::number(myCraft->course().toDegrees())+",";
        // struct tm style: years since 1900, months 0-11.
        msg+=""+QString::number(fixDate.year()-1900)+",";
        msg+=""+QString::number(fixDate.month()-1)+",";
        msg+=""+QString::number(fixDate.day())+",";
        msg+=""+QString::number(fixTime.hour())+",";
        msg+=""+QString::number(fixTime.minute())+",";
        msg+=""+QString::number(fixTime.second())+",";
        msg+=""+QString::number(mGeoidSeparation,'f',1)+"\n";

        //qDebug()<<">>FANET+:"<<msg;
        mSerial.write(msg.toStdString().c_str(),msg.toStdString().length());
        mWaitForFNFOk = true;
    }
    else{
        mRedetectTimeout++;
        if(mRedetectTimeout==30)
        {
            qDebug()<<"try detecting FANET";
            querrySerialNumber();
            querryExpirationDate();
            configureAircraftType();
            receiveEnable(mReceiveEnabled);
            flarmEnable(mFlarmEnabled);
            mRedetectTimeout = 0;
        }
    }
}

/* Once per GPS second. The time pulse is wired straight to the module, and the
   state has to reach it within 300 ms of that pulse, so the fix sentence drives
   the transmission rather than a free-running timer. */
void FanetPlusInterface::setGpsDateTimeStr(QString fixDate, QString fixTime)
{
    if (!flightOutputAllowed()) return;
    // NMEA: ddMMyy and hhmmss.zz, the fractional part not always present.
    const QTime time = QTime::fromString(fixTime,
                                         fixTime.contains('.') ? "hhmmss.z" : "hhmmss");
    QDate date = QDate::fromString(fixDate, "ddMMyy");
    if(date.isValid() && date.year() < 2000)
        date = date.addYears(100);          // two-digit year rollover

    if(!time.isValid() || !date.isValid())
        return;

    mGpsUtc = QDateTime(date, time, Qt::UTC);
    mGpsUtcAge.restart();

    transmitStateData();
}

void FanetPlusInterface::setGeoidSeparation(float meters)
{
    if (!flightOutputAllowed()) return;
    mGeoidSeparation = meters;
    mGeoidSeparationValid = true;
}

/* Only a fallback path. While there is a fix the state goes out with it, from
   setGpsDateTimeStr(); this keeps module detection running when there is no fix
   to carry it. */
void FanetPlusInterface::retransmitTimerTick()
{
    const bool gpsIsDriving = mGpsUtc.isValid()
                              && mGpsUtcAge.isValid()
                              && mGpsUtcAge.elapsed() < 3000;
    if(gpsIsDriving)
        return;

    transmitStateData();
}

void FanetPlusInterface::resetFlightTelemetry()
{
    mGpsUtc = QDateTime();
    mGpsUtcAge.invalidate();
    mGeoidSeparationValid = false;
    mWaitForFNFOk = false;
    mFlightGeneration = FlightDataSession::instance().generation();
}

bool FanetPlusInterface::flightOutputAllowed()
{
    const auto &session = FlightDataSession::instance();
    if (mFlightGeneration != session.generation()) resetFlightTelemetry();
    const Aircraft &aircraft = AircraftManager::instance().aircraft;
    if (!session.allowsFlightSideEffects() || !aircraft.legacyFlightOutputsAllowed()) return false;
    // A source reset or typed-to-scalar handoff leaves incomplete primary data.
    // Never transmit neutral backing as a measured position/heading/MSL/vario.
    return !aircraft.sourceStateWasReset()
        || (aircraft.available(FlightDataRouter::Field::Coordinate)
            && aircraft.available(FlightDataRouter::Field::GroundSpeed)
            && aircraft.available(FlightDataRouter::Field::Course)
            && aircraft.gpsMslHeightAvailable()
            && aircraft.available(FlightDataRouter::Field::VerticalSpeed));
}
