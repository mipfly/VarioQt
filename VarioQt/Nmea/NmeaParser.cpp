#include "NmeaParser.h"
#include "NmeaChecksum.h"
#include <QCoreApplication>
#include "Avionics/FlightDataSession.h"
#include "Avionics/FlightDataRouter.h"
#include <QThread>
#include <QTimer>
#include <cmath>

#include <QStringList>
#include <QTime>
#include <QDebug>
#include <QDateTime>
#include <QElapsedTimer>
#include <QFile>

#include "Application/ApplicationManager.h"

#include "NavigationUtils/Coord.h"

#include "UnitsUtils/Speed.h"
#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Height.h"

NmeaParser::NmeaParser(QObject *parent) : QObject(parent), mExpiryTimer(this)
{
    mClock.start();
    mExpiryTimer.setInterval(200);
    connect(&mExpiryTimer, &QTimer::timeout, this, &NmeaParser::expireNavigation);
}

qint64 NmeaParser::monotonicNow() const
{
    if (mNow) return mNow();
    return mRouter ? mRouter->nowMs() : mClock.elapsed();
}

void NmeaParser::watchFreshness()
{
    if (QCoreApplication::instance() && !mExpiryTimer.isActive()) mExpiryTimer.start();
}

QDeadlineTimer NmeaParser::navigationDeadline() const
{
    if (QThread::currentThread() != thread() || !mFixValid || mRmcAt < 0 || mGgaAt < 0)
        return {};
    const qint64 now = monotonicNow();
    if (now < mRmcAt || now < mGgaAt)
        return {};
    const qint64 age = now - qMin(mRmcAt, mGgaAt);
    if (age >= NavigationTimeoutMs)
        return {};
    return QDeadlineTimer(NavigationTimeoutMs - age, Qt::PreciseTimer);
}

void NmeaParser::resetFlightValidity()
{
    mFixValid = false;
    mRmcAt = mGgaAt = mGgaNoFixAt = -1;
    mHeldRmc.clear();
    mExpiryTimer.stop();
}

// A loss is a LIVE observation of its own; Replay and DEMO never receive it.
bool NmeaParser::beginLossPublication()
{
    if (!mWasRouterBound) return true;
    if (!mRouter || mRouter->transitionPending()) return false;
    const auto token = mRouter->captureLiveReceipt();
    if (!mRouter->accepts(token, FlightDataRouter::Field::Fix)) return false;
    mDeliveryToken = token;
    return true;
}

void NmeaParser::loseNavigation()
{
    mFixValid = false;
    mRmcAt = mGgaAt = mGgaNoFixAt = -1;
    mHeldRmc.clear();
    if (!beginLossPublication()) return;
    PublicationScope publication(mRouter.data());
    emit fixSignalGood(false); // also retires position, speed, course and altitude
    emit flightFieldUnavailable(int(FlightDataRouter::Field::Hdop));
    emit flightFieldUnavailable(int(FlightDataRouter::Field::Geoid));
    emit receiverDataLost();
}

void NmeaParser::expireNavigation()
{
    if (QThread::currentThread() != thread() || mParsing) return;
    const qint64 now = monotonicNow();
    const auto stale = [now](qint64 at) { return at >= 0 && (now < at || now - at > NavigationTimeoutMs); };
    if (stale(mGgaNoFixAt)) { mGgaNoFixAt = -1; mHeldRmc.clear(); }
    if (stale(mRmcAt)) {
        loseNavigation();
    } else if (stale(mGgaAt)) {
        mGgaAt = -1;
        if (beginLossPublication()) {
            PublicationScope publication(mRouter.data());
            for (auto field : {FlightDataRouter::Field::Coordinate, FlightDataRouter::Field::GpsAltitude,
                               FlightDataRouter::Field::Hdop, FlightDataRouter::Field::Geoid})
                emit flightFieldUnavailable(int(field));
        }
    }
    if (mRmcAt < 0 && mGgaAt < 0 && mGgaNoFixAt < 0) mExpiryTimer.stop();
}

void NmeaParser::navigationLinkLost()
{
    if (QThread::currentThread() != thread()) return;
    // Lines of the closed connection that are still queued must not revive it.
    for (int i = mPendingAcquisition.size() - 1; i >= 0; --i)
        if (mPendingAcquisition.at(i).channel == FlightIngress::Receiver) mPendingAcquisition.removeAt(i);
    if (mRmcChannel == FlightIngress::External) return; // an external source supplies navigation
    if (mRmcAt < 0 && mGgaAt < 0) { mFixValid = false; mGgaNoFixAt = -1; mHeldRmc.clear(); return; }
    loseNavigation();
}

void NmeaParser::processRMC(QString msg)
{
    QStringList tokens = msg.split(",");
    if (tokens.size() < 10) { mFixValid = false; emit fixSignalGood(false); return; }
    mRmcAt = monotonicNow();
    mHeldRmc.clear();
    mRmcChannel = mChannel;
    watchFreshness();
    emit fixDataGood();
    Speed fixSpeed;
    Angle fixCourse;

    bool courseGood = false;
    mFixValid = false;
    bool speedGood = false;

    if(tokens.at(2)!="")
    {
        if(tokens.at(2)=="A")mFixValid = true;
        else
        {
            mFixValid = false;
            emit fixSignalGood(false);
            return;
        }
    }
    if (!mFixValid) { emit fixSignalGood(false); return; }
    // A current GGA without fix outranks an RMC claiming one.
    if (mGgaNoFixAt >= 0 && monotonicNow() - mGgaNoFixAt <= NavigationTimeoutMs) {
        mFixValid = false; mHeldRmc = msg; return;
    }
    if(tokens.at(7)!="")
    {
        float v = tokens.at(7).toFloat(&speedGood);
        speedGood = speedGood && std::isfinite(v) && v >= 0;
        fixSpeed = Speed::fromKnots(v);
    }
    if(tokens.at(8)!="")
    {
        float v = tokens.at(8).toFloat(&courseGood);
        courseGood = courseGood && std::isfinite(v) && v >= 0 && v <= 360;
        fixCourse = Angle::fromDegrees(v);
    }
    if(tokens.at(9)!="")
    {
        emit fixDateStrReceived(tokens.at(9));
    }
    if(tokens.at(1)!="")
    {
        emit fixTimeStrReceived(tokens.at(1));
    }
    if(tokens.at(9)!="" && tokens.at(1)!="")
    {
        emit fixDateTimeStrReceived(tokens.at(9),tokens.at(1));
    }

    if(mFixValid)
    {
        if (speedGood) emit fixSpeedReceived(fixSpeed);
        else emit flightFieldUnavailable(int(FlightDataRouter::Field::GroundSpeed));
        if (!courseGood) emit flightFieldUnavailable(int(FlightDataRouter::Field::Course));
        emit fixSignalGood(true);
        if(courseGood && speedGood)
        {
            emit fixSpeedCourseReceived(fixSpeed,fixCourse);
            emit fixCourseReceived(fixCourse);
        }
    }
}

void NmeaParser::processGVAR(QString msg)
{
    //$GVAR,verticalSpeed,MSLHeight,temperature,dinamicPressure
    //[1]verticalSpeed in cm/sec
    //[2]MSLHeight in meters
    //[3]temperature interiour in C degrees
    //[4]differentialPressure in mBars*100
    //[5]instant tas
    //[6]pitch*100
    //[7]roll*100
    //[8]magnetom_x
    //[9]magnetom_y
    //[10]magnetom_z
    QStringList tokens = msg.split(",");
    Height height;
    Speed verticalSpeed;

    if(tokens.length()<3)return;

    if(tokens.at(1)!="")
    {
        verticalSpeed = Speed(tokens.at(1).toFloat()/100);
    }
    if(tokens.at(2)!="")
    {
        height = Height::fromMeters(tokens.at(2).toInt());
    }

    if(tokens.length()>4)
    {
        bool ok = false;
        float dinPressure = tokens.at(4).toFloat(&ok)/100;
        if (ok && std::isfinite(dinPressure)) emit varioDinamicPressureChanged(dinPressure);
        else emit flightFieldUnavailable(int(FlightDataRouter::Field::DynamicPressure));
    }

    bool vsOk = false, hOk = false;
    const float vs = tokens.at(1).toFloat(&vsOk);
    tokens.at(2).toInt(&hOk);
    if (vsOk && std::isfinite(vs)) emit varioVerticalSpeedChanged(verticalSpeed);
    else emit flightFieldUnavailable(int(FlightDataRouter::Field::VerticalSpeed));
    if (hOk) emit varioMslHeightChanged(height);
    else emit flightFieldUnavailable(int(FlightDataRouter::Field::BarometricAltitude));
}

void NmeaParser::processGVARRAW(QString msg)
{
    //$GVARRAW,gyrx,gyry,gyrz,accx,accy,accz,magx,magy,magz
    //[1]gyrx
    //[2]gyry
    //[3]gyrz
    //[4]accx
    //[5]accy
    //[6]accz
    //[7]magx
    //[8]magy
    //[9]magz

    QStringList tokens = msg.split(",");
    SensorData sensorData;

    if(tokens.length()<3)return;

    if (tokens.at(1) != "") {
        sensorData.gyroscope.x = tokens.at(1).toInt();
    }
    if (tokens.at(2) != "") {
        sensorData.gyroscope.y = tokens.at(2).toInt();
    }
    if (tokens.at(3) != "") {
        sensorData.gyroscope.z = tokens.at(3).toInt();
    }

    if (tokens.at(4) != "") {
        sensorData.accelerometer.x = tokens.at(4).toInt();
    }
    if (tokens.at(5) != "") {
        sensorData.accelerometer.y = tokens.at(5).toInt();
    }
    if (tokens.at(6) != "") {
        sensorData.accelerometer.z = tokens.at(6).toInt();
    }

    if (tokens.at(7) != "") {
        sensorData.magnetometer.x = tokens.at(7).toInt();
    }
    if (tokens.at(8) != "") {
        sensorData.magnetometer.y = tokens.at(8).toInt();
    }
    if (tokens.at(9) != "") {
        sensorData.magnetometer.z = tokens.at(9).toInt();
    }

    emit rawDataReceived(sensorData);
}

void NmeaParser::processSVAR(QString msg)
{
    QStringList tokens = msg.split(",");
    if(tokens.length()>4)
    {
        bool ok = false;
        float dinPressure = tokens.at(4).toFloat(&ok)/100;
        if (ok && std::isfinite(dinPressure)) emit varioDinamicPressureChanged(dinPressure);
        else emit flightFieldUnavailable(int(FlightDataRouter::Field::DynamicPressure));
    }
}

void NmeaParser::processGGA(QString msg)
{
    QStringList tokens = msg.split(",");
    if (tokens.size() < 10) {
        if (!mFixValid) return;
        emit flightFieldUnavailable(int(FlightDataRouter::Field::Coordinate));
        emit flightFieldUnavailable(int(FlightDataRouter::Field::GpsAltitude));
        return;
    }
    bool qualityOk = false;
    const int quality = tokens.at(6).toInt(&qualityOk);
    if (!qualityOk || quality <= 0) {
        mGgaNoFixAt = monotonicNow();
        mGgaAt = -1;
        watchFreshness();
        if (mFixValid) { mFixValid = false; emit fixSignalGood(false); }
        return;
    }
    // GGA agrees again: apply the RMC that was held back, keeping its receipt time.
    mGgaNoFixAt = -1;
    if (!mHeldRmc.isEmpty()) {
        const QString held = mHeldRmc;
        const qint64 receivedAt = mRmcAt;
        if (monotonicNow() - receivedAt <= NavigationTimeoutMs) {
            processRMC(held);
            mRmcAt = receivedAt;
            if (mWasRouterBound && !mRouter) return;
        }
        mHeldRmc.clear();
    }
    if(!mFixValid)return;
    mGgaAt = monotonicNow();
    watchFreshness();
    Coord fixCoord;
    bool fixGood = true;
    Height height;
    float hdop;

    if(tokens.at(1)!="")
    {
        QTime snapTime = QTime::fromString(tokens.at(1),"HHmmss.z");
        fixCoord.setSnaptime(snapTime);
    }
    else
    {
        fixGood = false;
    }
    if(tokens.at(2)!="")
    {
        fixCoord.setLat(Latitude::fromNmeaString(tokens.at(2),tokens.at(3)));
    }
    else
    {
        fixGood = false;
    }
    if(tokens.at(4)!="")
    {
        fixCoord.setLon(Longitude::fromNmeaString(tokens.at(4),tokens.at(5)));
    }
    else
    {
        fixGood = false;
    }
    bool altitudeOk = false;
    const float altitude = tokens.at(9).toFloat(&altitudeOk);
    altitudeOk = altitudeOk && std::isfinite(altitude) && std::abs(altitude) < 100000;
    if (altitudeOk)
    {
        height = Height::fromMeters(altitude);
        fixCoord.setGpsHeight(height.toMeters());
    }
    // Legacy Coord/OLC requires embedded integer altitude with no absence flag.
    // Fail closed instead of delivering an uninitialized/fabricated altitude.
    fixGood = fixGood && altitudeOk;
    bool hdopOk = false;
    hdop = tokens.at(8).toFloat(&hdopOk);
    if (hdopOk && std::isfinite(hdop)) emit fixHdopReceived(hdop);
    else emit flightFieldUnavailable(int(FlightDataRouter::Field::Hdop));

    // Field 11 carries the geoid separation, paired with the altitude in field
    // 9 that was read above -- the two belong to the same fix and are only
    // meaningful together.
    if(tokens.count()>11 && tokens.at(11)!="")
    {
        bool ok = false;
        const float geoid = tokens.at(11).toFloat(&ok);
        if (ok && std::isfinite(geoid)) {
            // Kept for ADS-L traffic, whose altitude is above the ellipsoid.
            mGeoidSeparation = geoid;
            mGeoidSeparationValid = true;
            emit fixGeoidSeparationReceived(geoid);
        }
        else emit flightFieldUnavailable(int(FlightDataRouter::Field::Geoid));
    }

    bool latOk = false, lonOk = false;
    const double lat = tokens.at(2).toDouble(&latOk);
    const double lon = tokens.at(4).toDouble(&lonOk);
    fixGood = fixGood && latOk && lonOk && std::isfinite(lat) && std::isfinite(lon)
            && lat >= 0 && lon >= 0 && std::fmod(lat, 100) < 60 && std::fmod(lon, 100) < 60
            && lat <= 9000 && lon <= 18000
            && (tokens.at(3) == "N" || tokens.at(3) == "S")
            && (tokens.at(5) == "E" || tokens.at(5) == "W");
    if(fixGood)emit fixCoordonateReceived(fixCoord);
    else emit flightFieldUnavailable(int(FlightDataRouter::Field::Coordinate));
    if (altitudeOk) emit fixHeightReceived(height);
    else emit flightFieldUnavailable(int(FlightDataRouter::Field::GpsAltitude));
}

void NmeaParser::processGPRO(QString msg)
{
    QStringList tokens = msg.split(",");
    int rpm;
    int consumption;
    int fuelTicks;
    int fuelButtonIndex;

    if(tokens.at(1)!="")
    {
        fuelTicks = tokens.at(1).toInt();
        emit btFuelCountReceived(fuelTicks);
    }
    if(tokens.at(2)!="")
    {
        rpm = tokens.at(2).toInt();
        emit btRpmReceived(rpm);
    }
    if(tokens.at(3)!="")
    {
        consumption = tokens.at(3).toInt();
        emit btFuelConsumptionReceived(consumption);
    }
    if(tokens.at(8)!="")
    {
        fuelButtonIndex = tokens.at(8).toInt();
        emit btFuelResetButtonIndexReceived(fuelButtonIndex);
    }
}

void NmeaParser::processFSCL(QString msg)
{
    int cDry,cAct,cWet;
    QStringList tokens = msg.split(",");
    if(tokens.count()<4)return;
    cDry = tokens.at(1).toInt();
    cAct = tokens.at(2).toInt();
    cWet = tokens.at(3).toInt();
    emit btFuelCapacytiReceived(cDry,cAct,cWet);
}

void NmeaParser::processGVER(QString msg)
{
    QStringList tokens = msg.split(",");
    if(tokens.size()<3)return;
    QString vers;
    if(tokens.at(1)!="")
    {
        if(tokens.at(2).front()=='B')vers = "Standard";
        else vers = "Instant";
    }
    if(tokens.at(1)!="")
    {
        vers += ":"+tokens.at(1);
    }
    emit varioFirmwareVersionReceived(vers);
}

void NmeaParser::processGSN(QString msg)
{
    QStringList tokens = msg.split(",");
    if(tokens.count()<2)return;
    emit varioSerialNumberReceived(tokens.at(1));
}

namespace
{
/* Battery capacity-curve logging, off by default and switched on from
   Avionics -> Batt log. Appends one line per $GBAT to raw.bat (next to
   raw.log, i.e. /mnt/mipfly on the device).

   Append, not truncate: a discharge curve spans reboots, so the file keeps
   growing until it is deleted. Flushed per line so the tail — the part that
   matters, right before the battery dies — is handed to the kernel instead of
   sitting in Qt's buffer.

   uptime_ms is monotonic from the first sample: the wall clock can jump when
   NTP or GPS sets it, which would otherwise scramble the time axis. */
void logBatteryToRawBat(int rawVoltage, int level, int charging)
{
    static QFile         file;
    static QElapsedTimer since;
    static bool          failed = false;

    if(!ApplicationManager::instance().loggingSettings.batteryLog())
    {
        // Switched off from the menu: close now, and allow a later switch-on to
        // retry even if a previous open had failed.
        if(file.isOpen())file.close();
        failed = false;
        return;
    }

    if(failed)
        return;

    if(!file.isOpen())
    {
        file.setFileName("raw.bat");
        if(!file.open(QFile::WriteOnly | QFile::Append))
        {
            qDebug()<<"raw.bat: cannot open for append:"<<file.errorString();
            failed = true;      // don't retry on every sentence
            return;
        }
        since.start();
        if(file.size() == 0)
            file.write("# iso_time,uptime_ms,raw,volts,percent,charging\n");
    }

    // raw is volts*100 (see the field description above), kept in the log as
    // received so the scaling can still be corrected when processing.
    const QString line = QString("%1,%2,%3,%4,%5,%6\n")
            .arg(QDateTime::currentDateTime().toString(Qt::ISODate))
            .arg(since.elapsed())
            .arg(rawVoltage)
            .arg(rawVoltage < 0 ? QString() : QString::number(rawVoltage / 100.0,'f',2))
            .arg(level)
            .arg(charging);

    file.write(line.toUtf8());
    file.flush();
}
}

void NmeaParser::processGBAT(QString msg)
{
    // $GBAT,<voltage*100>,<level%>,<charging>*<checksum>
    // [1] battery voltage multiplied by 100 (e.g. 381 = 3.81V)
    // [2] battery level in percent (0-100)
    // [3] charging status: 1 = charging, 0 = not charging
    //     Note: checksum is appended to field [3] after '*', strip it before parsing.

    // Strip optional NMEA checksum from the last field before splitting
    QString clean = msg;
    int starPos = clean.lastIndexOf('*');
    if (starPos != -1)
        clean = clean.left(starPos);

    QStringList tokens = clean.split(",");
    if (tokens.count() < 4) return;

    bool ok = false;

    // -1 marks "not present in this sentence" for the temporary raw.bat log.
    int loggedVoltage  = -1;
    int loggedLevel    = -1;
    int loggedCharging = -1;

    if (tokens.at(1) != "")
    {
        int voltageRaw = tokens.at(1).toInt(&ok);
        if (ok)
        {
            loggedVoltage = voltageRaw;
            // Convert from voltage*100 to microvolts to match sysfs format
            int32_t voltageUv = static_cast<int32_t>(voltageRaw) * 10000;
            emit batteryVoltageReceived(voltageUv);
        }
    }

    if (tokens.at(2) != "")
    {
        int16_t level = static_cast<int16_t>(tokens.at(2).toInt(&ok));
        if (ok)
        {
            loggedLevel = level;
            emit batteryLevelReceived(level);
        }
    }

    if (tokens.at(3) != "")
    {
        bool charging = (tokens.at(3).toInt() == 1);
        loggedCharging = charging ? 1 : 0;
        emit batteryChargingReceived(charging);
    }

    logBatteryToRawBat(loggedVoltage,loggedLevel,loggedCharging);   // TEMPORARY
}

bool NmeaParser::nmeaChecksumOk(const QString &msg)
{
    const QString line = msg.trimmed();
    const int star = line.lastIndexOf('*');
    if(!line.startsWith('$') || star < 1 || star + 3 != line.length())
        return false;
    bool ok = false;
    const int expected = line.mid(star + 1, 2).toInt(&ok, 16);
    if(!ok)
        return false;
    const QByteArray body = line.mid(1, star - 1).toLatin1();
    unsigned char sum = 0;
    for(char c : body)
        sum ^= static_cast<unsigned char>(c);
    return sum == expected;
}

/* $PADSL,T,<amt>,<addr>,<lat>,<lon>,<alt>,<gs>,<trk>,<climb>,<cat>,<fstate>,
          <emerg>,<ts>,<hfom>,<vfom>,<vacc>,<relay>,<rssi>,<freq>*hh
   One line per ADS-L traffic packet received by the vario board's own
   SX1262 (the ESP32 firmware does all of ADS-L; see MipFlyOne
   docs/SOM_UART_ADSL.md). An empty field means "not available".
   Units: degrees, metres above the WGS84 ellipsoid, m/s, degrees true.
   ts is a quarter-second slot within a 15 s cycle, not a clock time, so the
   receive time is used for "last seen".
   $PADSL,S (status) lines carry nothing the instrument displays. */
void NmeaParser::processPADSL(QString msg)
{
    if(!nmeaChecksumOk(msg))
        return;
    const QString line = msg.trimmed();
    QStringList tokens = line.left(line.lastIndexOf('*')).split(",");
    if(tokens.count() < 20 || tokens.at(1) != "T")
        return;

    bool okType = false, okAddr = false, okLat = false, okLon = false;
    const int addressType = tokens.at(2).toInt(&okType);
    const quint32 address = tokens.at(3).toUInt(&okAddr, 16);
    const double lat = tokens.at(4).toDouble(&okLat);
    const double lon = tokens.at(5).toDouble(&okLon);
    // Without identity or position there is nothing to place on the plot.
    if(!okType || !okAddr || !okLat || !okLon)
        return;

    FanetPlusCraft craft;
    craft.setSource(FanetPlusCraft::SourceAdsl);
    craft.setAddress(addressType, address);
    craft.setCoord(Coord(lat, lon));

    bool ok = false;
    const float altitudeWgs84 = tokens.at(6).toFloat(&ok);
    if(ok)
    {
        // A target within radio range shares our geoid closely enough.
        craft.setGpsHeight(Height::fromMeters(altitudeWgs84));
        craft.setMslHeight(Height::fromMeters(
                               altitudeWgs84 - (mGeoidSeparationValid ? mGeoidSeparation : 0.0f)));
    }
    const float groundSpeed = tokens.at(7).toFloat(&ok);
    if(ok) craft.setSpeed(Speed(groundSpeed));
    const float track = tokens.at(8).toFloat(&ok);
    if(ok) craft.setCourse(Angle::fromDegrees(track));
    const float climb = tokens.at(9).toFloat(&ok);
    if(ok) craft.setVerticalSpeed(Speed(climb));
    const int category = tokens.at(10).toInt(&ok);
    if(ok) craft.setAdslCategory(category);
    const float rssi = tokens.at(18).toFloat(&ok);
    if(ok) craft.setRssi(qRound(rssi));

    emit adslTrafficReceived(craft);
}

/* FANET, received by the same SX1262 on the vario board (MipFlyOne
   docs/SOM_UART_ADSL.md):
   $PFNT,T,<addr>,<lat>,<lon>,<alt>,<gs>,<trk>,<climb>,<actype>,<online>,<rssi>,<snr>
   $PFNT,G,<addr>,<lat>,<lon>,<state>,<online>,<rssi>,<snr>
   $PFNT,N,<addr>,<name>
   addr is the 24-bit FANET address (manufacturer + id). Unlike ADS-L, FANET
   altitude is already above mean sea level. $PFNT,I (diagnostics) is
   handled by HardwareManager. */
void NmeaParser::processPFNT(QString msg)
{
    if(!nmeaChecksumOk(msg))
        return;
    const QString line = msg.trimmed();
    const QStringList tokens = line.left(line.lastIndexOf('*')).split(",");
    if(tokens.count() < 4)
        return;

    bool okAddr = false;
    const quint32 address = tokens.at(2).toUInt(&okAddr, 16);
    if(!okAddr)
        return;

    if(tokens.at(1) == "N")
    {
        // The name may itself have been split if it ever carried a comma;
        // the sender replaces those, but rejoin to be safe.
        emit fanetNameReceived(address, tokens.mid(3).join(",").trimmed());
        return;
    }

    const bool tracking = tokens.at(1) == "T" && tokens.count() >= 13;
    const bool ground = tokens.at(1) == "G" && tokens.count() >= 9;
    if(!tracking && !ground)
        return;

    bool okLat = false, okLon = false;
    const double lat = tokens.at(3).toDouble(&okLat);
    const double lon = tokens.at(4).toDouble(&okLon);
    if(!okLat || !okLon)
        return;

    FanetPlusCraft craft;
    craft.setSource(FanetPlusCraft::SourceFanet);
    craft.setAddress(FanetPlusCraft::AddrFanet, address);
    craft.setCoord(Coord(lat, lon));

    bool ok = false;
    if(tracking)
    {
        const float alt = tokens.at(5).toFloat(&ok);
        if(ok)
        {
            craft.setMslHeight(Height::fromMeters(alt));
            craft.setGpsHeight(Height::fromMeters(
                                   alt + (mGeoidSeparationValid ? mGeoidSeparation : 0.0f)));
        }
        const float gs = tokens.at(6).toFloat(&ok);
        if(ok) craft.setSpeed(Speed(gs));
        const float trk = tokens.at(7).toFloat(&ok);
        if(ok) craft.setCourse(Angle::fromDegrees(trk));
        const float climb = tokens.at(8).toFloat(&ok);
        if(ok) craft.setVerticalSpeed(Speed(climb));
        const int type = tokens.at(9).toInt(&ok);
        if(ok) craft.setFanetType(type);
    }
    else
    {
        const int state = tokens.at(5).toInt(&ok);
        craft.setGroundState(ok ? state : 0);
    }
    // <rssi>,<snr> are the last two fields of both T and G.
    const int rssiField = tracking ? 11 : 7;
    const float rssi = tokens.at(rssiField).toFloat(&ok);
    if(ok) craft.setRssi(qRound(rssi));
    const float snr = tokens.at(rssiField + 1).toFloat(&ok);
    if(ok) craft.setSnr(qRound(snr));
    emit fanetTrafficReceived(craft);
}

void NmeaParser::parseMessage(QString msg)
{
    parseAcquisition({FlightDataRouter::Token{}, msg});
}

void NmeaParser::parseAcquisition(FlightAcquisitionItem item)
{
    if (QThread::currentThread() != thread() || (mWasRouterBound && !mRouter)) return;
    mPendingAcquisition.enqueue(item); // never restamp, including nested ingress
    if (mParsing || mDrainScheduled) return;
    drainAcquisition();
}

bool NmeaParser::bindFlightRouter(FlightDataRouter &router)
{
    if (QThread::currentThread() != thread() || !router.onOwnerThread()
            || router.thread() != thread() || (mWasRouterBound && mRouter != &router)) return false;
    if (mWasRouterBound) return true;
    mWasRouterBound = true; mRouter = &router;
    connect(&router, &FlightDataRouter::transitionRequestResolved, this,
            [this] { scheduleAcquisitionDrain(); }, Qt::DirectConnection);
    return true;
}

void NmeaParser::scheduleAcquisitionDrain()
{
    if (mParsing || mDrainScheduled || mPendingAcquisition.isEmpty()) return;
    mDrainScheduled = true;
    QTimer::singleShot(0, this, [this] {
        mDrainScheduled = false;
        drainAcquisition();
    });
}

void NmeaParser::drainAcquisition()
{
    if (mParsing || mPendingAcquisition.isEmpty()) return;
    if (mWasRouterBound && !mRouter) { mPendingAcquisition.clear(); return; }
    // Deterministic boundary-first ordering, independent of zero-timer ordering.
    // The coordinator's resolved notification retries this queue afterwards.
    if (mRouter && mRouter->transitionPending()) return;
    const auto item = mPendingAcquisition.dequeue();
    {
        mParsing = true;
        struct ParsingGuard { bool &flag; ~ParsingGuard() { flag = false; } } guard{mParsing};
        PublicationScope publication(mRouter.data());
        if ((!mRouter || mRouter->accepts(item.token, FlightDataRouter::Field::Fix))
                && item.token.origin == FlightSourceOrigin::Live) parseSentence(item);
    }
    scheduleAcquisitionDrain();
}

void NmeaParser::parseSentence(const FlightAcquisitionItem &item)
{
    if (item.token.generation != mDeliveryToken.generation) resetFlightValidity();
    mDeliveryToken = item.token;
    mChannel = item.channel;
    const QString msg = item.line;
    emit gpsMessageReceivedInternal(msg);
    if (mWasRouterBound && !mRouter) return;
    emit gnssSentenceAccepted(item);
    if (mWasRouterBound && !mRouter) return;
#ifdef GPS_PASS_ALL
    gpsMessageReceived(msg);
    if (mWasRouterBound && !mRouter) return;
#endif
    if(msg.startsWith("$GNRMC"))
    {
#ifndef GPS_PASS_ALL
        emit gpsMessageReceived(msg);
        if (mWasRouterBound && !mRouter) return;
#endif
        // Navigation state accepts checksum-valid sentences only.
        if (nmeaChecksumValid(msg.toLatin1())) processRMC(msg.left(msg.lastIndexOf('*')));
    }
    if(msg.startsWith("$GNGGA"))
    {
#ifndef GPS_PASS_ALL
        emit gpsMessageReceived(msg);
        if (mWasRouterBound && !mRouter) return;
#endif
        // Navigation state accepts checksum-valid sentences only.
        if (nmeaChecksumValid(msg.toLatin1())) processGGA(msg.left(msg.lastIndexOf('*')));
    }
    if(msg.startsWith("$GVARRAW"))
    {
        processGVARRAW(msg);
    }
    if(msg.startsWith("$GVAR,"))
    {
        processGVAR(msg);
    }
    if(msg.startsWith("$FSCL"))
    {
        processFSCL(msg);
    }
    if(msg.startsWith("$SVAR"))
    {
        processSVAR(msg);
    }
    if(msg.startsWith("$GPRO"))
    {
        processGPRO(msg);
    }
    if(msg.startsWith("$GVER"))
    {
        processGVER(msg);
    }
    if(msg.startsWith("$GSN"))
    {
        processGSN(msg);
    }
    if(msg.startsWith("$GBAT"))
    {
        processGBAT(msg);
    }
    if(msg.startsWith("$PADSL"))
    {
        processPADSL(msg);
    }
    if(msg.startsWith("$PFNT"))
    {
        processPFNT(msg);
    }
    if(msg.startsWith("$PCAL") && nmeaChecksumOk(msg))
    {
        const QString line = msg.trimmed();
        emit pcalReceived(line.left(line.lastIndexOf('*')).split(","));
    }
    if((msg.startsWith("$PMAG") || msg.startsWith("$PHDG")) && nmeaChecksumOk(msg))
    {
        const QString line = msg.trimmed();
        const QStringList fields = line.left(line.lastIndexOf('*')).split(",");
        if(msg.startsWith("$PMAG"))
            emit pmagReceived(fields);
        else
            emit phdgReceived(fields);
    }
}
