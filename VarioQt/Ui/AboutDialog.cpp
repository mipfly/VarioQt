/*
VarioQt
Copyright (C) 2019  SC TechSwarm SRL

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "AboutDialog.h"

#include <QFile>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollBar>
#include <QTextEdit>
#include <QTimer>
#include <QVBoxLayout>

#include "GlobalDefines.h"
#include "Application/ApplicationManager.h"
#include "Application/BuildInfo.h"
#include "Application/Version.h"
#include "Connectivity/AccountConnectionManager.h"
#include "Hardware/HardwareManager.h"
#include "Hardware/MagnetometerManager.h"
#ifdef __ARMEL__
#include "Threads/Fb2SPIThread.h"
#endif
#include "Nmea/NmeaParserManager.h"
#include "Ui/ChangeLog.h"

#include <cmath>

namespace {
const int Margin = 10;   // screen edge to dialog, like ChangeLog/Warning/MenuDialog

QTextEdit *makeColumn(QWidget *parent, const QFont &font)
{
    QTextEdit *edit = new QTextEdit(parent);
    edit->setFont(font);
    edit->setReadOnly(true);
    edit->setFrameShape(QFrame::NoFrame);
    edit->setLineWrapMode(QTextEdit::WidgetWidth);
    edit->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);   // a long id must not clip
    edit->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    edit->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    edit->verticalScrollBar()->setSingleStep(edit->fontMetrics().lineSpacing());
    return edit;
}

void setKeepingScroll(QTextEdit *edit, const QString &text)
{
    if (edit->toPlainText() == text)
        return;
    const int pos = edit->verticalScrollBar()->value();
    edit->setPlainText(text);
    edit->verticalScrollBar()->setValue(pos);
}
} // namespace

QString AboutDialog::applicationText()
{
    QStringList lines;
    lines << tr("VarioQt")
          << tr("Version: %1").arg(Version::VarioQTVersion())
          << tr("Commit: %1").arg(BuildInfo::commitShort())
          << tr("Source: %1").arg(BuildInfo::stateLabel())
          << tr("Built: %1").arg(BuildInfo::date())
          << tr("Time: %1").arg(BuildInfo::time() == QLatin1String("unknown")
                                    ? BuildInfo::time() : BuildInfo::time() + QStringLiteral(" UTC"))
          << tr("Platform: %1").arg(BuildInfo::platform());
    return lines.join("\n");
}

QString AboutDialog::systemText()
{
    QStringList lines;
    lines << tr("System")
          << tr("OS: %1").arg(Version::OSVersion().trimmed())
          << tr("Firmware: %1").arg(Version::getFirmwareVersion())
          << tr("Vario: %1").arg(NmeaParserManager::instance().varioSerialNumber())
          << QStringLiteral("id = ") + AccountConnectionManager().accountId();
    return lines.join("\n");
}

namespace {
// Vario board scales at +-8 g and +-1000 dps: ICM-42688/45686 32.8 counts/dps,
// LSM6DSR 35 mdps/count (28.57 counts/dps); 4096 counts/g for all of them.
const double AccCountsPerG = 4096.0;
double gyroCountsPerDps(const QString &imuName)
{
    return imuName.startsWith("LSM6", Qt::CaseInsensitive) ? 1000.0 / 35.0 : 32.8;
}
const qint64 StaleMs = 3000;          // 10 Hz/1 Hz lines older than this are "no data"
const qint64 StatusStaleMs = 25000;   // $PADSL,I comes every 10 s

bool fresh(const QElapsedTimer &t, qint64 ms = StaleMs) { return t.isValid() && t.elapsed() < ms; }
// BMP390 operating range (300-1100 hPa): sea level to about 9000 m
bool baroPressurePlausible(double pa) { return pa >= 30000 && pa <= 110000; }

QStringList fields(const QString &line)
{
    const int star = line.lastIndexOf('*');
    return (star > 0 ? line.left(star) : line).trimmed().split(',');
}
} // namespace

void AboutDialog::parseVarioLine(Diag &d, const QString &line)
{
    if (line.startsWith("$GVAR,")) {
        const QStringList f = fields(line);
        bool okV = false, okH = false;
        const double v = f.value(1).toDouble(&okV);
        const int h = f.value(2).toInt(&okH);
        if (okV && okH) {
            d.varioMs = v / 100.0;
            d.baroHeightM = h;
            d.varAge.start();
        }
    } else if (line.startsWith("$PRAW,D,")) {
        // $PRAW,D,frames,ax,ay,az,gx,gy,gz,<6 cal>,mx,my,mz,pressure_Pa,temp_C,height_m,vario,...
        const QStringList f = fields(line);
        if (f.size() < 22)
            return;
        for (int i = 0; i < 3; ++i) {
            d.acc[i]  = f.at(3 + i).toInt();
            d.gyro[i] = f.at(6 + i).toInt();
            d.mag[i]  = f.at(15 + i).toInt();
        }
        d.pressurePa   = f.at(18).toDouble();
        d.temperatureC = f.at(19).toDouble();
        d.rawHeightM   = f.at(20).toDouble();
        d.pressureHistory.append(d.pressurePa);
        if (d.pressureHistory.size() > 30)
            d.pressureHistory.removeFirst();
        d.rawAge.start();
    } else if (line.startsWith("$PRAW,I,")) {
        // $PRAW,I,imu_name,imu_ok,bmp_init,bmp_ok,boot_pressure,frames,seconds_left
        const QStringList f = fields(line);
        if (f.size() < 6)
            return;
        d.imuName  = f.at(2);
        d.imuOk    = f.at(3) == "1";
        d.baroInit = f.at(4).toInt();
        d.baroBootPa = f.size() > 6 ? f.at(6).toDouble() : 0;
        /* The board's own bmp_ok also requires 975-1030 hPa at boot, which
           fails above about 300 m. Judge it here: init OK and a boot pressure
           within the BMP390's range, the same window as the live check. */
        if (d.baroBootPa > 0)
            d.baroOk = d.baroInit == 0 && baroPressurePlausible(d.baroBootPa);
        else
            d.baroOk = f.at(5) == "1";
        d.infoSeen = true;
    } else if (line.startsWith("$PPERF,")) {
        // $PPERF,window_s,loop_avg_us,loop_max_us,overruns,frames_per_s,max_frames,radio,radio_cpu,polls
        const QStringList f = fields(line);
        if (f.size() < 8)
            return;
        d.loopAvgUs    = f.at(2).toInt();
        d.loopMaxUs    = f.at(3).toInt();
        d.overruns     = f.at(4).toInt();
        d.framesPerS   = f.at(5).toInt();
        d.radioPresent = f.at(7) == "1";
        d.perfAge.start();
    } else if (line.startsWith("$PADSL,I,")) {
        // $PADSL,I,role,tx_on,test_s,nmea_lines,nmea_bad,fix,sats,pps,...
        const QStringList f = fields(line);
        if (f.size() < 10)
            return;
        d.pps = f.at(9).toInt();
        d.statusAge.start();
    } else if (line.startsWith("$GBAT,")) {
        const QStringList f = fields(line);
        if (f.size() < 4)
            return;
        d.batteryV   = f.at(1).toInt() / 100.0;
        d.batteryPct = f.at(2).toInt();
        d.charging   = f.at(3) == "1";
        d.batAge.start();
    }
}

void AboutDialog::parseGnssLine(Diag &d, const QString &line)
{
    // $xxGGA,time,lat,N,lon,E,quality,sats,hdop,alt,M,...
    if (line.size() < 7 || line.mid(3, 4) != QLatin1String("GGA,"))
        return;
    const QStringList f = fields(line);
    if (f.size() < 10)
        return;
    d.ggaQuality = f.at(6).toInt();
    d.ggaSats = f.at(7).toInt();
    bool ok = false;
    d.gnssAltM = f.at(9).toDouble(&ok);
    d.gnssAltValid = ok && d.ggaQuality > 0;
    d.ggaAge.start();
}

QString AboutDialog::diagnosticsText(const Diag &d)
{
    QStringList l;
    const QString noData = tr("no data");
    l << tr("Sensors");

    // Boot-time sensor checks, as the board reports them
    if (d.infoSeen) {
        l << tr("IMU: %1 %2").arg(d.imuName, d.imuOk ? tr("OK") : tr("FAIL"));
        if (d.baroOk)
            l << tr("Baro: OK");
        else if (d.baroInit != 0 || d.baroBootPa <= 0)
            l << tr("Baro: FAIL (init %1)").arg(d.baroInit);
        else
            l << tr("Baro: FAIL (boot %1 hPa)").arg(d.baroBootPa / 100.0, 0, 'f', 1);
    } else {
        l << tr("IMU/Baro check: %1").arg(noData);
    }

    if (fresh(d.rawAge)) {
        const double ax = d.acc[0] / AccCountsPerG, ay = d.acc[1] / AccCountsPerG, az = d.acc[2] / AccCountsPerG;
        l << tr("Acc g: %1 %2 %3").arg(ax, 0, 'f', 2).arg(ay, 0, 'f', 2).arg(az, 0, 'f', 2);
        l << tr("|Acc|: %1 g").arg(std::sqrt(ax * ax + ay * ay + az * az), 0, 'f', 2);
        const double gs = gyroCountsPerDps(d.imuName);
        l << tr("Gyro dps: %1 %2 %3").arg(d.gyro[0] / gs, 0, 'f', 1)
                                     .arg(d.gyro[1] / gs, 0, 'f', 1)
                                     .arg(d.gyro[2] / gs, 0, 'f', 1);
        l << tr("Mag: %1 %2 %3").arg(d.mag[0]).arg(d.mag[1]).arg(d.mag[2]);
        l << tr("Pressure: %1 hPa").arg(d.pressurePa / 100.0, 0, 'f', 2);
        l << tr("Baro temp: %1 C").arg(d.temperatureC, 0, 'f', 1);
    } else {
        l << tr("Raw sensors: %1").arg(noData);
    }

    // Barometric height and a plausibility check
    if (fresh(d.varAge)) {
        l << tr("Baro height: %1 m").arg(d.baroHeightM);
        l << tr("Vario: %1 m/s").arg(d.varioMs, 0, 'f', 1);
    } else {
        l << tr("Baro height: %1").arg(noData);
    }
    if (d.gnssAltValid && fresh(d.ggaAge)) {
        l << tr("GNSS height: %1 m").arg(qRound(d.gnssAltM));
        if (fresh(d.varAge))
            l << tr("Baro-GNSS: %1 m").arg(d.baroHeightM - qRound(d.gnssAltM));
    }
    QString baro;
    if (!fresh(d.rawAge) || d.pressureHistory.size() < 10) {
        baro = noData;
    } else {
        double lo = d.pressureHistory.first(), hi = lo;
        for (double p : d.pressureHistory) { lo = qMin(lo, p); hi = qMax(hi, p); }
        if (!baroPressurePlausible(d.pressurePa))
            baro = tr("OUT OF RANGE");
        else if (hi == lo)
            baro = tr("STUCK");
        else
            baro = tr("OK (noise %1 Pa)").arg(hi - lo, 0, 'f', 1);
        if (d.infoSeen && !d.baroOk)
            baro = tr("FAIL");
    }
    l << tr("Baro check: %1").arg(baro);

    // Compass (magnetometer on the vario board)
    l << QString() << tr("Compass");
    const MagnetometerManager &mag = MagnetometerManager::instance();
    if (!mag.infoKnown()) {
        l << tr("Magnetometer: %1").arg(noData);
    } else {
        l << tr("Magnetometer: %1 %2, %3/s").arg(mag.sensorName(), mag.sensorOk() ? tr("OK") : tr("FAIL"))
                 .arg(mag.samplesPerS());
        if (fresh(d.rawAge) && mag.utPerLsb() > 0) {
            const double k = mag.utPerLsb();
            l << tr("Raw uT: %1 %2 %3").arg(d.mag[0] * k, 0, 'f', 1).arg(d.mag[1] * k, 0, 'f', 1)
                                       .arg(d.mag[2] * k, 0, 'f', 1);
        }
        l << tr("Calibrated: %1").arg(mag.boardCalibrated() ? tr("yes") : tr("NO"));
        QString state;
        switch (mag.headingState()) {
        case MagnetometerManager::Ok: state = tr("OK"); break;
        case MagnetometerManager::Disturbed: state = tr("disturbed (gyro)"); break;
        case MagnetometerManager::NoCalibration: state = tr("not calibrated"); break;
        case MagnetometerManager::NoSensor: state = tr("no sensor"); break;
        case MagnetometerManager::Vertical: state = tr("unit vertical"); break;
        case MagnetometerManager::Settling: state = tr("settling"); break;
        default: state = noData; break;
        }
        if (mag.headingAvailable())
            l << tr("Heading: %1 true (%2 mag)").arg(mag.trueHeadingDeg(), 0, 'f', 0)
                     .arg(mag.magneticHeadingDeg(), 0, 'f', 0);
        l << tr("Heading state: %1").arg(state);
        if (mag.boardCalibrated())
            l << tr("Field %1%, dip %2 deg").arg(mag.fieldPct()).arg(mag.dipDeg(), 0, 'f', 1);
        if (mag.declinationKnown())
            l << tr("Declination: %1 deg").arg(mag.declinationDeg(), 0, 'f', 1);
    }

    l << QString() << tr("Timing");
#ifdef __ARMEL__
    QString te;
    switch (Fb2SPIThread::teStatus()) {
    case Fb2SPIThread::TeStatus::Present: te = tr("present"); break;
    case Fb2SPIThread::TeStatus::Missing: te = tr("MISSING (timer)"); break;
    case Fb2SPIThread::TeStatus::NoLine:  te = tr("no GPIO (timer)"); break;
    default:                              te = tr("unknown"); break;
    }
    l << tr("LCD TE: %1").arg(te);
#endif
    QString pps;
    if (!fresh(d.statusAge, StatusStaleMs))
        pps = tr("no report");
    else if (d.pps == 2)
        pps = tr("locked");
    else if (d.pps == 1)
        pps = tr("pulses, not locked");
    else
        pps = tr("not present");
    l << tr("GNSS PPS: %1").arg(pps);
    if (fresh(d.ggaAge))
        l << tr("GNSS: %1, %2 sats").arg(d.ggaQuality > 0 ? tr("fix") : tr("no fix")).arg(d.ggaSats);
    else
        l << tr("GNSS: %1").arg(noData);
    if (fresh(d.perfAge, 25000)) {
        l << tr("ESP32 load: %1%").arg(d.loopAvgUs / 1000);
        l << tr("ESP32 max: %1 ms").arg(d.loopMaxUs / 1000);
        l << tr("Overruns: %1").arg(d.overruns);
        l << tr("Sensor rate: %1/s").arg(d.framesPerS);
        l << tr("Radio: %1").arg(d.radioPresent ? tr("present") : tr("absent"));
    } else {
        l << tr("ESP32 load: %1").arg(noData);
    }
    if (fresh(d.batAge))
        l << tr("Battery: %1 V %2%%3").arg(d.batteryV, 0, 'f', 2).arg(d.batteryPct)
                                     .arg(d.charging ? tr(" chg") : QString());
    else
        l << tr("Battery: %1").arg(noData);
    return l.join("\n");
}

void AboutDialog::varioLine(const QString &line)
{
    for (const QString &one : line.split('\n', Qt::SkipEmptyParts))
        parseVarioLine(mDiag, one.trimmed());
}

void AboutDialog::gnssLine(const QString &line)
{
    for (const QString &one : line.split('\n', Qt::SkipEmptyParts))
        parseGnssLine(mDiag, one.trimmed());
}

void AboutDialog::showAbout()
{
    (new AboutDialog())->QDialog::show();
}

AboutDialog::AboutDialog(QWidget *parent)
    : QDialog(parent), mLandscape(ApplicationManager::instance().landscapeMode())
{
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_DeleteOnClose);

    QFont font(ApplicationManager::menuFontName());
    font.setPixelSize(ApplicationManager::menuFontSize());
    font.setStyleStrategy(QFont::NoAntialias);

    mTitle = new QLabel(tr("Diagnostics"), this);
    mTitle->setFont(font);
    mTitle->setAlignment(Qt::AlignCenter);
    mTitle->setStyleSheet("background: black; color: white; padding: 2px;");

    mLeft = makeColumn(this, font);
    if (mLandscape)
        mRight = makeColumn(this, font);

    mHint = new QLabel(QFile::exists(ChangeLog::filePath()) ? tr("B1 close   B4 notes") : tr("B1 close"), this);
    mHint->setFont(font);
    mHint->setAlignment(Qt::AlignCenter);
    mHint->setStyleSheet("background: black; color: white; padding: 2px;");

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(1, 1, 1, 1);
    layout->setSpacing(0);
    layout->addWidget(mTitle);
    if (mLandscape) {
        QHBoxLayout *columns = new QHBoxLayout;
        columns->setSpacing(4);
        columns->setContentsMargins(4, 0, 4, 0);
        columns->addWidget(mLeft, 1);
        columns->addWidget(mRight, 1);
        layout->addLayout(columns, 1);
    } else {
        layout->addWidget(mLeft, 1);
    }
    layout->addWidget(mHint);
    setStyleSheet("AboutDialog { background: white; border: 1px solid black; }");

    // The last radio status line is kept by HardwareManager; seed PPS from it.
    parseVarioLine(mDiag, HardwareManager::instance().adslStatus());
    connect(&HardwareManager::instance().varioServ, &LocalServerConnection::dataReady,
            this, &AboutDialog::varioLine);
    connect(&HardwareManager::instance().gpsServ, &LocalServerConnection::dataReady,
            this, &AboutDialog::gnssLine);

    refresh();

    // Live sensor values; the vario serial number and account id can also
    // arrive after start-up.
    mTimer = new QTimer(this);
    mTimer->setInterval(500);
    connect(mTimer, &QTimer::timeout, this, &AboutDialog::refresh);
    mTimer->start();

    connect(&HardwareManager::instance(), &HardwareManager::gpioPressed,
            this, &AboutDialog::gpioPressed);
}

void AboutDialog::refresh()
{
    // Keep the raw sensor stream ($PRAW at 10 Hz, 10 s per request) running.
    if (!mStreamRequested.isValid() || mStreamRequested.elapsed() > 5000) {
        HardwareManager::instance().startSensorDump(10);
        mStreamRequested.start();
    }
    const QString diag = diagnosticsText(mDiag);
    if (mLandscape) {
        setKeepingScroll(mLeft, diag);
        setKeepingScroll(mRight, applicationText() + "\n\n" + systemText());
    } else {
        setKeepingScroll(mLeft, diag + "\n\n" + applicationText() + "\n\n" + systemText());
    }
}

void AboutDialog::scrollLines(int lines)
{
    for (QTextEdit *edit : {mLeft, mRight}) {
        if (!edit) continue;
        QScrollBar *bar = edit->verticalScrollBar();
        bar->setValue(bar->value() + lines * bar->singleStep());
    }
}

void AboutDialog::gpioPressed(int btn)
{
    if (!ApplicationManager::instance().isActiveWidget(this))
        return;

    if (btn == ApplicationManager::instance().getDownButton())
        scrollLines(1);
    else if (btn == ApplicationManager::instance().getUpButton())
        scrollLines(-1);
    else if (btn == 4)
        ChangeLog::showNotes();     // the release notes, as About used to open directly
    else if (btn == 1)
        close();
}

void AboutDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);

    // Nearly full screen, either way round.
    const bool landscape = ApplicationManager::instance().landscapeMode();
    const int  screenW   = landscape ? LCD_HEIGHT : LCD_WIDTH;
    const int  screenH   = landscape ? LCD_WIDTH  : LCD_HEIGHT;
    setFixedSize(screenW - 2 * Margin, screenH - 2 * Margin);
    move(Margin, Margin);

    ApplicationManager::instance().pushNewWidget(this);
}

void AboutDialog::hideEvent(QHideEvent *event)
{
    QDialog::hideEvent(event);
    if (mTimer)
        mTimer->stop();
    HardwareManager::instance().startSensorDump(0);     // stop the raw stream
    ApplicationManager::instance().deleteWidget(this);
}
