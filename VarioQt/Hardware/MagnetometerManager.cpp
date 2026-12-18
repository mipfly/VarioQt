#include "MagnetometerManager.h"

#include <QDateTime>
#include <cmath>

#include "Application/ApplicationManager.h"
#include "Application/VarioQSettings.h"
#include "Avionics/AircraftManager.h"
#include "Avionics/FlightDataRouter.h"
#include "Hardware/HardwareManager.h"
#include "Nmea/NmeaParserManager.h"
#include "Utils/Wmm.h"

namespace {
const int HeadingStaleMs = 1500;      // $PHDG comes at 10 Hz
const double RepaintStepDeg = 0.5;    // smaller changes do not repaint the compass
const Eigen::Vector3d ScreenNormal(0, 0, 1); // accelerometer +Z with the screen up

double wrap360(double a)
{
    a = std::fmod(a, 360.0);
    return a < 0 ? a + 360.0 : a;
}
} // namespace

MagnetometerManager &MagnetometerManager::instance()
{
    static MagnetometerManager manager;
    return manager;
}

MagnetometerManager::MagnetometerManager()
{
    connect(&NmeaParserManager::instance().parser, &NmeaParser::pmagReceived, this, &MagnetometerManager::pmag);
    connect(&NmeaParserManager::instance().parser, &NmeaParser::phdgReceived, this, &MagnetometerManager::phdg);

    VarioQSettings settings;
    if (settings.contains("Compass/TopX")) {
        mTopPortrait = Eigen::Vector3d(settings.value("Compass/TopX").toDouble(),
                                       settings.value("Compass/TopY").toDouble(),
                                       settings.value("Compass/TopZ").toDouble());
        mTopKnown = mTopPortrait.norm() > 0.5;
        if (mTopKnown) mTopPortrait.normalize();
    }
    if (settings.contains("Compass/LastLat")) {
        mLat = settings.value("Compass/LastLat").toDouble();
        mLon = settings.value("Compass/LastLon").toDouble();
        mPositionKnown = std::isfinite(mLat) && std::isfinite(mLon) && std::fabs(mLat) <= 90 && std::fabs(mLon) <= 180;
    }
    mDeclinationTimer.setInterval(60000);
    connect(&mDeclinationTimer, &QTimer::timeout, this, &MagnetometerManager::updateDeclination);
    mDeclinationTimer.start();
    updateDeclination();
    // The first position after start-up gives the declination at once
    connect(&AircraftManager::instance().aircraft, &Aircraft::coordChanged, this, [this] {
        if (!mPositionKnown) updateDeclination();
    });
}

void MagnetometerManager::updateDeclination()
{
    const auto &aircraft = AircraftManager::instance().aircraft;
    const Coord c = aircraft.coord();
    if (aircraft.available(FlightDataRouter::Field::Coordinate) && c.isValid()) {
        const double lat = c.getLat().toDouble(), lon = c.getLon().toDouble();
        if (std::isfinite(lat) && std::isfinite(lon) && std::fabs(lat) <= 90 && std::fabs(lon) <= 180) {
            // Keep it for the next start without a fix; only when it moved
            // noticeably (declination changes by ~1 deg per 100 km at most here)
            if (!mPositionKnown || std::fabs(lat - mLat) > 0.2 || std::fabs(lon - mLon) > 0.2) {
                VarioQSettings settings;
                settings.setValue("Compass/LastLat", lat);
                settings.setValue("Compass/LastLon", lon);
            }
            mLat = lat;
            mLon = lon;
            mPositionKnown = true;
        }
    }
    if (!mPositionKnown)
        return;
    const QDate today = QDateTime::currentDateTimeUtc().date();
    const Wmm::Field f = Wmm::compute(mLat, mLon, 0.0, Wmm::decimalYear(today.year(), today.dayOfYear()));
    mDeclination = f.declinationDeg;
    mDeclinationKnown = std::isfinite(mDeclination);
}

bool MagnetometerManager::expectedField(double *fieldUt, double *dipDeg) const
{
    if (!mPositionKnown)
        return false;
    const QDate today = QDateTime::currentDateTimeUtc().date();
    const Wmm::Field f = Wmm::compute(mLat, mLon, 0.0, Wmm::decimalYear(today.year(), today.dayOfYear()));
    if (fieldUt) *fieldUt = f.totalNt / 1000.0;
    if (dipDeg) *dipDeg = f.inclinationDeg;
    return true;
}

bool MagnetometerManager::headingAvailable() const
{
    return mHeadingValid && (mState == Ok || mState == Disturbed) && mHeadingAge.isValid()
           && mHeadingAge.elapsed() < HeadingStaleMs;
}

double MagnetometerManager::trueHeadingDeg() const
{
    return wrap360(mMagHeading + (mDeclinationKnown ? mDeclination : 0.0));
}

Eigen::Vector3d MagnetometerManager::topNow() const
{
    // Landscape turns the picture 90 deg clockwise: its top is the portrait right edge
    return ApplicationManager::instance().landscapeMode() ? Eigen::Vector3d(mTopPortrait.cross(ScreenNormal))
                                                          : mTopPortrait;
}

void MagnetometerManager::sendForward()
{
    if (!mTopKnown)
        return;
    mForwardLandscape = ApplicationManager::instance().landscapeMode();
    const Eigen::Vector3d f = (topNow() - ScreenNormal).normalized();
    HardwareManager::instance().sendVarioCommand(
        QString("$STMF,%1,%2,%3").arg(f.x(), 0, 'f', 4).arg(f.y(), 0, 'f', 4).arg(f.z(), 0, 'f', 4));
}

void MagnetometerManager::startSamples(int seconds)
{
    HardwareManager::instance().sendVarioCommand(QString("$STMS,%1").arg(seconds));
}

void MagnetometerManager::stopSamples()
{
    HardwareManager::instance().sendVarioCommand("$STMS,0");
}

void MagnetometerManager::query()
{
    HardwareManager::instance().sendVarioCommand("$STMQ");
}

void MagnetometerManager::clearCalibration()
{
    VarioQSettings settings;
    settings.remove("Compass/Cal");
    settings.remove("Compass/CalSensor");
    HardwareManager::instance().sendVarioCommand("$STCR,M");
}

QString MagnetometerManager::calibrationSentence(const Eigen::Vector3d &b, const Eigen::Matrix3d &M, double fieldUt,
                                                 double dipDeg)
{
    QString s = QString("$STCM,%1,%2,%3").arg(b.x(), 0, 'f', 2).arg(b.y(), 0, 'f', 2).arg(b.z(), 0, 'f', 2);
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c)
            s += "," + QString::number(M(r, c), 'g', 8);
    s += QString(",%1,%2").arg(fieldUt, 0, 'f', 2).arg(dipDeg, 0, 'f', 2);
    quint8 ck = 0;
    const QByteArray bytes = s.toLatin1();
    for (int i = 1; i < bytes.size(); ++i)
        ck ^= quint8(bytes.at(i));
    return s + QString("*%1").arg(ck, 2, 16, QChar('0')).toUpper();
}

void MagnetometerManager::storeCalibration(const MagCalibrationFit::Result &r, const Eigen::Vector3d &top)
{
    const QString sentence = calibrationSentence(r.b, r.M, r.fieldUt, r.dipDeg);
    mTopPortrait = top.normalized();
    mTopKnown = true;
    VarioQSettings settings;
    settings.setValue("Compass/TopX", mTopPortrait.x());
    settings.setValue("Compass/TopY", mTopPortrait.y());
    settings.setValue("Compass/TopZ", mTopPortrait.z());
    settings.setValue("Compass/Cal", sentence);
    settings.setValue("Compass/CalSensor", mSensorName);
    HardwareManager::instance().sendVarioCommand(sentence);
    sendForward();
}

void MagnetometerManager::restoreFromSettingsIfNeeded()
{
    // The board lost its calibration (erased flash): give it back the copy,
    // once, if it was made with the same kind of sensor
    if (mRestoreTried || !mSensorOk || mBoardCalSet)
        return;
    mRestoreTried = true;
    VarioQSettings settings;
    const QString sentence = settings.value("Compass/Cal").toString();
    if (sentence.startsWith("$STCM,") && settings.value("Compass/CalSensor").toString() == mSensorName)
        HardwareManager::instance().sendVarioCommand(sentence);
}

void MagnetometerManager::pmag(const QStringList &f)
{
    const QString kind = f.value(1);
    if (kind == "S" && f.count() >= 12) {
        MagCalibrationFit::Sample s;
        s.seq = f.at(2).toUInt();
        s.mag = Eigen::Vector3d(f.at(3).toDouble(), f.at(4).toDouble(), f.at(5).toDouble());
        s.acc = Eigen::Vector3d(f.at(6).toDouble(), f.at(7).toDouble(), f.at(8).toDouble());
        s.gyro = Eigen::Vector3d(f.at(9).toDouble(), f.at(10).toDouble(), f.at(11).toDouble());
        emit sampleReceived(s);
    } else if (kind == "I" && f.count() >= 10) {
        mInfoKnown = true;
        mSensorOk = f.at(2) == "1";
        mSensorName = f.at(3);
        mUtPerLsb = f.at(6).toDouble();
        mSamplesPerS = f.at(7).toInt();
        mBoardCalSet = f.at(8) == "1";
        sendForward();
        restoreFromSettingsIfNeeded();
        emit infoChanged();
    } else if (kind == "Q" && f.count() >= 3) {
        mBoardCalSet = f.at(2) == "1";
        emit calibrationReport(mBoardCalSet, f);
        emit infoChanged();
    } else if (kind == "E") {
        emit calibrationRefused(f.value(2));
    }
}

void MagnetometerManager::phdg(const QStringList &f)
{
    if (f.count() < 5)
        return;
    // The screen was rotated: the forward axis changes with it, at once
    if (mTopKnown && ApplicationManager::instance().landscapeMode() != mForwardLandscape)
        sendForward();
    const bool wasAvailable = headingAvailable();
    const double before = mMagHeading;
    mState = HeadingState(f.at(2).toInt());
    mFieldPct = f.at(3).toInt();
    mDip = f.at(4).toDouble() / 10.0;
    mHeadingValid = !f.at(1).isEmpty();
    if (mHeadingValid)
        mMagHeading = f.at(1).toDouble() / 10.0;
    mHeadingAge.start();
    const double moved = std::fabs(std::remainder(mMagHeading - before, 360.0));
    if (headingAvailable() != wasAvailable || (headingAvailable() && moved >= RepaintStepDeg))
        emit headingChanged();
}
