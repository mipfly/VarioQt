#include "NmeaParser.h"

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

NmeaParser::NmeaParser(QObject *parent) : QObject(parent)
{

}

void NmeaParser::processRMC(QString msg)
{
    emit fixDataGood();
    QStringList tokens = msg.split(",");
    Speed fixSpeed;
    Angle fixCourse;

    bool courseGood = false;

    if(tokens.at(2)!="")
    {
        if(tokens.at(2)=="A")mFixValid = true;
        else
        {
            emit fixSignalGood(false);
            return;
        }
    }
    if(tokens.at(7)!="")
    {
        fixSpeed = Speed::fromKnots(tokens.at(7).toFloat());
    }
    if(tokens.at(8)!="")
    {
        fixCourse = Angle::fromDegrees(tokens.at(8).toFloat());
        courseGood = true;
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
        emit fixSpeedReceived(fixSpeed);
        emit fixSignalGood(true);
        if(courseGood)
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
        float dinPressure = tokens.at(4).toFloat()/100;
        emit varioDinamicPressureChanged(dinPressure);
    }

    emit varioVerticalSpeedChanged(verticalSpeed);
    emit varioMslHeightChanged(height);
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
        float dinPressure = tokens.at(4).toFloat()/100;
        emit varioDinamicPressureChanged(dinPressure);
    }
}

void NmeaParser::processGGA(QString msg)
{
    if(!mFixValid)return;
    QStringList tokens = msg.split(",");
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
    if(tokens.at(9)!="")
    {
        float heightMeters = tokens.at(9).toFloat();
        height = Height::fromMeters(heightMeters);
        fixCoord.setGpsHeight(height.toMeters());
    }
    if(tokens.at(8)!="")
    {
        hdop = tokens.at(8).toFloat();
        emit fixHdopReceived(hdop);
    }

    // Field 11 carries the geoid separation, paired with the altitude in field
    // 9 that was read above -- the two belong to the same fix and are only
    // meaningful together.
    if(tokens.count()>11 && tokens.at(11)!="")
    {
        emit fixGeoidSeparationReceived(tokens.at(11).toFloat());
    }

    if(fixGood)emit fixCoordonateReceived(fixCoord);
    emit fixHeightReceived(height);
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

void NmeaParser::parseMessage(QString msg)
{
    emit gpsMessageReceivedInternal(msg);
#ifdef GPS_PASS_ALL
    gpsMessageReceived(msg);
#endif
    if(msg.startsWith("$GNRMC"))
    {
#ifndef GPS_PASS_ALL
        emit gpsMessageReceived(msg);
#endif
        processRMC(msg);
    }
    if(msg.startsWith("$GNGGA"))
    {
#ifndef GPS_PASS_ALL
        emit gpsMessageReceived(msg);
#endif
        processGGA(msg);
    }
    if(msg.startsWith("$GVARRAW"))
    {
        processGVARRAW(msg);
    }
    if(msg.startsWith("$GVAR"))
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
}
