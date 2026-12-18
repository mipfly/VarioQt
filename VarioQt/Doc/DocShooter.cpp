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

#include "DocShooter.h"

#ifndef __ARMEL__

#include <QApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QPainter>
#include <QDataStream>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTextStream>
#include <QTimer>
#include <QWidget>
#include <QtMath>
#include <algorithm>

#include "Application/ApplicationManager.h"
#include "Application/VarioQSettings.h"
#include "GlobalDefines.h"
#include "Hardware/MagnetometerManager.h"
#include <cmath>
#include "Hardware/HardwareManager.h"
#include "NavigationWaypoint/TaskManager.h"
#include "Airspace/AirspaceManager.h"
#include "Ui/DynamicUi.h"

namespace {

/* The four case buttons, as the emulator spells them. Long press is the second
   row of keys, matching GpioEmulator::keyPressed. */
int shortKeyFor(int button)
{
    switch (button) {
    case 1: return Qt::Key_Q;
    case 2: return Qt::Key_W;
    case 3: return Qt::Key_E;
    case 4: return Qt::Key_R;
    }
    return 0;
}

int longKeyFor(int button)
{
    switch (button) {
    case 1: return Qt::Key_A;
    case 2: return Qt::Key_S;
    case 3: return Qt::Key_D;
    case 4: return Qt::Key_F;
    }
    return 0;
}

/* Degrees to the ddmm.mmmm / dddmm.mmmm halves of an NMEA position. */
QString nmeaLat(double deg)
{
    const double a = qFabs(deg);
    const int d = int(a);
    return QString("%1%2").arg(d, 2, 10, QChar('0'))
                          .arg((a - d) * 60.0, 7, 'f', 4, QChar('0'));
}

QString nmeaLon(double deg)
{
    const double a = qFabs(deg);
    const int d = int(a);
    return QString("%1%2").arg(d, 3, 10, QChar('0'))
                          .arg((a - d) * 60.0, 7, 'f', 4, QChar('0'));
}

/* Pages declared in the layout, so `page N` knows how far round to walk. */
int pagesInLayout(const QString &uiFileName)
{
    QFile f("ui/" + uiFileName);
    if (!f.open(QIODevice::ReadOnly)) return 0;
    const QString text = QString::fromUtf8(f.readAll());
    const int a = text.indexOf("<pages>");
    const int b = text.indexOf("</pages>", a);
    if (a < 0 || b < 0) return 0;
    return text.mid(a + 7, b - a - 7).trimmed().toInt();
}

} // namespace


bool DocShooter::requested(const QStringList &args)
{
    return args.contains("--shots");
}

void DocShooter::preconfigure(const QStringList &args)
{
    /* Sim mode has no script, so the layout comes off the command line. Both
       are read once while the UI is assembled, so this is the only moment they
       can be set. */
    if (args.contains("--sim")) {
        const int u = args.indexOf("--ui");
        if (u >= 0 && u + 1 < args.size()) DynamicUi::setUiFile(args.at(u + 1));
        const int l = args.indexOf("--land");
        if (l >= 0 && l + 1 < args.size())
            ApplicationManager::instance().setLandscapeMode(args.at(l + 1).toInt() != 0);
        return;
    }

    const int i = args.indexOf("--shots");
    if (i < 0 || i + 1 >= args.size()) return;

    QFile f(args.at(i + 1));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return;

    /* The whole file is scanned: `ui` and `land` take their first occurrence,
       but `set`/`setlist` may appear anywhere and all of them must land. */
    bool haveUi = false, haveLand = false;
    QTextStream in(&f);
    while (!in.atEnd()) {
        QString line = in.readLine();
        const int hash = line.indexOf('#');
        if (hash >= 0) line = line.left(hash);
        const QStringList p = line.trimmed()
                                  .split(QRegExp("\\s+"), QString::SkipEmptyParts);
        if (p.size() < 2) continue;
        const QString verb = p.at(0).toLower();
        if (!haveUi && verb == "ui") {
            DynamicUi::setUiFile(p.at(1));
            haveUi = true;
        } else if (!haveLand && verb == "land") {
            ApplicationManager::instance().setLandscapeMode(p.at(1).toInt() != 0);
            haveLand = true;
        } else if (verb == "set" && p.size() >= 3) {
            /* Most settings are read once during start-up -- which airspace
               files are active, which units the menus take -- so a script can
               only reach them from here. */
            VarioQSettings().setValue(p.at(1), p.at(2));
        } else if (verb == "setlist" && p.size() >= 3) {
            VarioQSettings().setValue(p.at(1), QVariant(p.mid(2)));
        }
    }
}

void DocShooter::start(const QStringList &args)
{
    const int i = args.indexOf("--shots");
    if (i < 0 || i + 1 >= args.size()) {
        qWarning() << "--shots needs a script path";
        QTimer::singleShot(0, qApp, [] { qApp->exit(2); });
        return;
    }
    QString outDir = "shots";
    const int o = args.indexOf("--outdir");
    if (o >= 0 && o + 1 < args.size()) outDir = args.at(o + 1);

    new DocShooter(args.at(i + 1), outDir);   // deletes itself when done
}


DocShooter::DocShooter(const QString &scriptPath, const QString &outDir)
    : mOutDir(outDir)
{
    if (!QDir().mkpath(mOutDir)) {
        qWarning() << "cannot create output directory" << mOutDir;
        QTimer::singleShot(0, qApp, [] { qApp->exit(2); });
        return;
    }
    if (!load(scriptPath)) {
        QTimer::singleShot(0, qApp, [] { qApp->exit(2); });
        return;
    }
    qInfo().noquote() << QString("DocShooter: %1 commands from %2 -> %3/")
                             .arg(mCommands.size()).arg(scriptPath).arg(mOutDir);

    /* The first frame needs longer than a normal settle: fonts, the waypoint
       list and the airspace thread are all still coming up. */
    schedule(900);
}

bool DocShooter::load(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "cannot read script" << path;
        return false;
    }
    QTextStream in(&f);
    int lineNo = 0;
    while (!in.atEnd()) {
        ++lineNo;
        QString line = in.readLine();
        const int hash = line.indexOf('#');
        if (hash >= 0) line = line.left(hash);
        line = line.trimmed();
        if (line.isEmpty()) continue;

        const QStringList parts = line.split(QRegExp("\\s+"), QString::SkipEmptyParts);
        Command c;
        c.verb = parts.first().toLower();
        c.args = parts.mid(1);
        c.line = lineNo;
        mCommands.append(c);
    }
    return true;
}

void DocShooter::schedule(int ms)
{
    QTimer::singleShot(ms, this, &DocShooter::step);
}

void DocShooter::fail(const Command &c, const QString &why)
{
    ++mErrors;
    qWarning().noquote() << QString("  line %1: %2 -- %3")
                                .arg(c.line).arg(c.verb, why);
}

void DocShooter::pushSentence(const QString &body)
{
    // body starts with '$' and carries no checksum yet.
    quint8 sum = 0;
    for (int i = 1; i < body.size(); ++i) sum ^= body.at(i).toLatin1();
    const QString checksum = QString("%1").arg(sum, 2, 16, QChar('0')).toUpper();

    HardwareManager::instance().gpsServ.pushFakeData(body + "*" + checksum + "\r\n");
}

/* Air vector (speed, course) plus the wind ("wind" verb); without wind the
   ground vector is the air vector, as before. */
void DocShooter::groundVector(double *kmh, double *deg) const
{
    const double a = qDegreesToRadians(mCourseDeg), w = qDegreesToRadians(mWindFromDeg);
    const double e = mSpeedKmh * qSin(a) - mWindKmh * qSin(w);
    const double n = mSpeedKmh * qCos(a) - mWindKmh * qCos(w);
    *kmh = std::sqrt(e * e + n * n);
    *deg = *kmh > 0.01 ? std::fmod(qRadiansToDegrees(std::atan2(e, n)) + 360.0, 360.0) : mCourseDeg;
}

void DocShooter::pushGps()
{
    /* A fix walks its clock forward a second at a time so elapsed-time and
       average-speed boxes have something to work with across a script. */
    const QTime t = QTime(11, 42, 0).addSecs(mFixSeconds++);
    const QString hms = t.toString("hhmmss") + ".00";
    const QString date = "180826";                   // 18 Aug 2026

    const QString lat = nmeaLat(mLat) + "," + (mLat >= 0 ? "N" : "S");
    const QString lon = nmeaLon(mLon) + "," + (mLon >= 0 ? "E" : "W");

    // RMC first: GGA is ignored until a valid fix has been seen.
    double groundKmh, groundDeg;
    groundVector(&groundKmh, &groundDeg);
    pushSentence(QString("$GNRMC,%1,A,%2,%3,%4,%5,%6,,,A")
                     .arg(hms, lat, lon)
                     .arg(groundKmh / 1.852, 0, 'f', 2)
                     .arg(groundDeg, 0, 'f', 1)
                     .arg(date));

    pushSentence(QString("$GNGGA,%1,%2,%3,1,11,0.8,%4,M,42.0,M,,")
                     .arg(hms, lat, lon)
                     .arg(mAltM, 0, 'f', 1));
}

void DocShooter::startFeed()
{
    // A replay is authoritative; never let the synthetic feed talk over it.
    if (mReplayTimer && mReplayTimer->isActive()) return;
    if (mFeed) return;
    mFeed = new QTimer(this);
    mFeed->setInterval(FeedMs);
    connect(mFeed, &QTimer::timeout, this, &DocShooter::feedTick);
    mFeed->start();
}

void DocShooter::stopSources()
{
    if (mFeed) mFeed->stop();
    if (mReplayTimer) mReplayTimer->stop();
}

void DocShooter::startReplay(const QString &path, int startLine, int rate)
{
    stopSources();
    mReplayPath = path;
    mReplayRate = qMax(1, rate);

    delete mReplayStream; mReplayStream = nullptr;
    delete mReplayFile;   mReplayFile   = nullptr;

    mReplayFile = new QFile(path, this);
    if (!mReplayFile->open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "replay: cannot open" << path;
        ++mErrors;
        delete mReplayFile; mReplayFile = nullptr;
        return;
    }
    mReplayStream = new QTextStream(mReplayFile);

    /* Skipping rather than seeking: the caller picks a moment by line number,
       which is what the log analysis that found the thermal produced. */
    for (int i = 1; i < startLine && !mReplayStream->atEnd(); ++i)
        mReplayStream->readLine();
    mReplayLine = startLine - 1;

    if (!mReplayTimer) {
        mReplayTimer = new QTimer(this);
        mReplayTimer->setTimerType(Qt::PreciseTimer);
        mReplayTimer->setInterval(FeedMs);
        connect(mReplayTimer, &QTimer::timeout, this, &DocShooter::replayTick);
    }
    mReplayTimer->start();

    qInfo().noquote() << QString("  replaying %1 from line %2 at %3x")
                             .arg(path).arg(startLine).arg(mReplayRate);
}

/* One sample's worth of log: everything up to and including the next $GVAR.
   The recorder interleaves $GVAR at 10 Hz with GPS at 5 Hz, so consuming one
   of these replays a tenth of a second of the flight. Returns false at the end
   of the log. */
bool DocShooter::feedOneSample()
{
    if (!mReplayStream || mReplayStream->atEnd())
        return false;

    HardwareManager &hw = HardwareManager::instance();
    for (int guard = 0; guard < 64; ++guard) {
        if (mReplayStream->atEnd()) return false;
        const QString line = mReplayStream->readLine().trimmed();
        ++mReplayLine;
        if (line.isEmpty()) continue;

        const bool varioLine = line.startsWith("$GVAR")
                            || line.startsWith("$SVAR")
                            || line.startsWith("$GBAT");
        if (varioLine) hw.varioServ.pushFakeData(line + "\r\n");
        else           hw.gpsServ.pushFakeData(line + "\r\n");

        if (line.startsWith("$GVAR")) break;
    }
    return true;
}

void DocShooter::replayTick()
{
    if (!mReplayStream || mReplayStream->atEnd()) {
        if (mReplayTimer) mReplayTimer->stop();
        return;
    }

    /* mReplayRate > 1 consumes that many samples per tick, which is how the
       speed control works. Everything wall-clock based -- the averages, the
       thermal detector -- is being fed faster than it expects while it does. */
    for (int sample = 0; sample < mReplayRate; ++sample)
        if (!feedOneSample()) break;
}

/* One bite of the catch-up, then back to the event loop. Doing the whole thing
   in one go would block the instrument for as long as it takes and stall the
   stream to the browser, so the page would freeze rather than show the flight
   winding forward. */
void DocShooter::ffStep()
{
    if (!mFfTarget) return;

    for (int i = 0; i < FfChunkSamples && mReplayLine < mFfTarget; ++i) {
        if (!feedOneSample()) { mFfTarget = 0; break; }

        /* Drive the task from the fixes while winding forward. Left to its own
           100 ms timer it would be looking once every hundred seconds of flight
           at this speed, and a turnpoint takes well under that to cross, so
           turnpoints were flown straight through unrecorded.

           Every fix, not every tenth: sampling a tenth of them caught the
           cylinders but still lost the last two turnpoints of this task, which
           is what a start and end line need -- a crossing is only seen when
           consecutive positions straddle it, and thinning them out breaks that.
           It costs about nine seconds on a catch-up that winds the whole flight,
           and nothing on the short ones that stepping produces. */
        TaskManager::instance().task.checkProgress();
    }

    if (mReplayLine >= mFfTarget)
        mFfTarget = 0;

    simSendLine();
    if (mFfTarget)
        QTimer::singleShot(0, this, &DocShooter::ffStep);
    else
        simRequestUrgent();
}

void DocShooter::feedTick()
{
    HardwareManager &hw = HardwareManager::instance();

    // Vario at 10 Hz. $GVAR carries cm/s and whole metres MSL.
    hw.varioServ.pushFakeData(QString("$GVAR,%1,%2,24,0,0\r\n")
                                  .arg(int(mClimbMs * 100))
                                  .arg(int(mAltM)));

    // Magnetometer heading at 10 Hz, as the vario board sends it ($PHDG is
    // magnetic: take the declination the instrument will add back off)
    if (mHeadingMode != 0) {
        double trueHdg = mHeadingMode == 1 ? mHeadingDeg : (mHeadingMode == 3 ? mCourseDeg : mCourseDeg - mDriftDeg);
        const MagnetometerManager &mag = MagnetometerManager::instance();
        double magHdg = std::fmod(trueHdg - (mag.declinationKnown() ? mag.declinationDeg() : 0.0) + 720.0, 360.0);
        const QString body = QString("$PHDG,%1,1,100,630").arg(int(std::lround(magHdg * 10)) % 3600);
        quint8 sum = 0;
        for (int i = 1; i < body.size(); ++i) sum ^= body.at(i).toLatin1();
        hw.varioServ.pushFakeData(body + QString("*%1\r\n").arg(sum, 2, 16, QChar('0')).toUpper());
    }

    if (++mTick % FixEveryTicks) return;

    /* One second of flight. Dead-reckoning the track rather than restating a
       fixed point is what gives the trail, the thermal detector and the
       averages something real to chew on -- a screenshot of a device that has
       been sitting at one coordinate shows dashes in half its boxes. */
    if (mHaveFix) {
        const double dtSec = (FeedMs * FixEveryTicks) / 1000.0;
        double groundKmh, groundDeg;
        groundVector(&groundKmh, &groundDeg);
        const double metres = (groundKmh / 3.6) * dtSec;
        const double rad = qDegreesToRadians(groundDeg);
        const double dLat = (metres * qCos(rad)) / 111320.0;
        const double cosLat = qCos(qDegreesToRadians(mLat));
        const double dLon = qFuzzyIsNull(cosLat)
                                ? 0.0
                                : (metres * qSin(rad)) / (111320.0 * cosLat);
        mLat += dLat;
        mLon += dLon;
        mAltM += mClimbMs * dtSec;

        // Circling. Without it a "thermal" is a straight line, and the thermal
        // assistant, the wind estimate and the detector all have nothing to
        // work on.
        if (!qFuzzyIsNull(mTurnDegPerSec)) {
            mCourseDeg += mTurnDegPerSec * dtSec;
            while (mCourseDeg >= 360.0) mCourseDeg -= 360.0;
            while (mCourseDeg < 0.0)    mCourseDeg += 360.0;
        }
    }

    if (mHaveFix) pushGps();

    // The battery sentence is slow-moving; once a second is plenty.
    const int mv = 330 + (42 * mBatteryPct) / 100;
    hw.varioServ.pushFakeData(QString("$GBAT,%1,%2,0\r\n").arg(mv).arg(mBatteryPct));
}

QList<QWidget *> DocShooter::visibleTopLevels()
{
    QList<QWidget *> out;
    const QWidgetList all = QApplication::topLevelWidgets();
    for (QWidget *w : all)
        if (w->isVisible() && w->width() > 0 && w->height() > 0)
            out.append(w);

    /* Painted back to front. Qt gives no stacking order for top levels, but on
       this device the main window is the only full-screen one and dialogs open
       over it in decreasing size, so area orders them correctly. Whatever the
       application itself calls the active widget is forced to the top. */
    std::stable_sort(out.begin(), out.end(), [](QWidget *a, QWidget *b) {
        return a->width() * a->height() > b->width() * b->height();
    });

    QWidget *top = ApplicationManager::instance().getLastWidget();
    if (top && out.removeOne(top)) out.append(top);
    return out;
}

QImage DocShooter::composite() const
{
    const bool landscape = ApplicationManager::instance().landscapeMode();
    const QSize canvas = landscape ? QSize(LCD_HEIGHT, LCD_WIDTH)
                                   : QSize(LCD_WIDTH, LCD_HEIGHT);

    QImage img(canvas, QImage::Format_RGB32);
    img.fill(Qt::white);

    QPainter p(&img);
    for (QWidget *w : visibleTopLevels()) {
        const QPixmap pm = w->grab();
        if (pm.isNull()) continue;
        /* A dialog reports the position it was moved to; the main window sits
           at the origin. Clamp so a dialog that Qt placed off-canvas under the
           offscreen platform still lands where the pilot would see it. */
        QPoint at = w->pos();
        if (w->width() < canvas.width())
            at.setX(qBound(0, at.x(), canvas.width() - w->width()));
        else
            at.setX(0);
        if (w->height() < canvas.height())
            at.setY(qBound(0, at.y(), canvas.height() - w->height()));
        else
            at.setY(0);
        p.drawPixmap(at, pm);
    }
    p.end();
    return img;
}

QImage DocShooter::toDevicePixels(const QImage &src)
{
    /* The same test Fb2SPIThread::buildFrameBuffer applies on the way to the
       ST7306: ink unless all three channels are at or above 0x80. Reproducing
       it here is the whole point -- a grey the desktop renders happily is a
       black pixel on the glass, and the manual has to show the black one. */
    QImage rgb = src.convertToFormat(QImage::Format_RGB32);
    QImage out(rgb.size(), QImage::Format_Mono);
    out.setColorTable({ qRgb(0, 0, 0), qRgb(255, 255, 255) });

    for (int y = 0; y < rgb.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(rgb.constScanLine(y));
        for (int x = 0; x < rgb.width(); ++x) {
            const QRgb c = line[x];
            const bool paper = qRed(c) >= 0x80 && qGreen(c) >= 0x80 && qBlue(c) >= 0x80;
            out.setPixel(x, y, paper ? 1 : 0);
        }
    }
    return out;
}

void DocShooter::step()
{
    if (mPc >= mCommands.size()) {
        stopSources();
        /* If the script ended with an input box still open we are running
           inside its exec(); close it so the nested loop unwinds, or the
           application never quits and the run has to be timed out. */
        for (int i = 0; i < 8; ++i) {
            QWidget *modal = QApplication::activeModalWidget();
            if (!modal) break;
            modal->close();
            QCoreApplication::processEvents();
        }
        qInfo().noquote() << QString("DocShooter: %1 screenshots, %2 error(s)")
                                 .arg(mShots).arg(mErrors);
        QTimer::singleShot(0, qApp, [this] { qApp->exit(mErrors ? 1 : 0); });
        return;
    }

    const Command c = mCommands.at(mPc++);
    int delay = mSettleMs;
    HardwareManager &hw = HardwareManager::instance();

    if (c.verb == "settle") {
        mSettleMs = c.args.value(0).toInt();
        delay = 0;

    } else if (c.verb == "wait") {
        delay = c.args.value(0).toInt();
    }

    /* Arm the next step *before* running this one. A menu entry that opens an
       input box calls QDialog::exec(), which does not return until the box is
       closed -- so the button press below never comes back, and scheduling at
       the end of this function would never happen. Timers do fire inside that
       nested loop, so an already-armed one carries the script on and lets the
       box itself be captured. */
    schedule(delay);

    if (c.verb == "settle" || c.verb == "wait") {
        // Already handled above.

    } else if (c.verb == "ui") {
        if (c.args.isEmpty()) fail(c, "needs a layout file name");
        else DynamicUi::setUiFile(c.args.at(0));

    } else if (c.verb == "land") {
        ApplicationManager::instance().setLandscapeMode(c.args.value(0).toInt() != 0);

    } else if (c.verb == "gps") {
        if (c.args.size() < 3) {
            fail(c, "needs lat lon altM [speedKmh] [courseDeg]");
        } else {
            mLat = c.args.at(0).toDouble();
            mLon = c.args.at(1).toDouble();
            mAltM = c.args.at(2).toDouble();
            if (c.args.size() > 3) mSpeedKmh = c.args.at(3).toDouble();
            if (c.args.size() > 4) mCourseDeg = c.args.at(4).toDouble();
            mHaveFix = true;
            pushGps();
            startFeed();
        }

    } else if (c.verb == "climb") {
        mClimbMs = c.args.value(0).toDouble();
        startFeed();

    } else if (c.verb == "speed") {
        mSpeedKmh = c.args.value(0).toDouble();

    } else if (c.verb == "course") {
        mCourseDeg = c.args.value(0).toDouble();

    } else if (c.verb == "turn") {
        // Degrees per second; a paraglider thermalling turns at roughly 20.
        mTurnDegPerSec = c.args.value(0).toDouble();

    } else if (c.verb == "heading") {
        // True heading from the magnetometer: fixed, "air" (where the glider
        // points: course flown through the air, see "wind"), or "off"
        const QString a = c.args.value(0);
        mHeadingMode = a == "off" ? 0 : (a == "air" ? 3 : 1);
        mHeadingDeg = a.toDouble();
        startFeed();

    } else if (c.verb == "wind") {
        // Wind <from deg> <km/h>: speed/course become the air vector, the
        // fixes carry the ground track the wind makes of it
        mWindFromDeg = c.args.value(0).toDouble();
        mWindKmh = c.args.value(1).toDouble();

    } else if (c.verb == "drift") {
        // Heading follows the course, offset: drift = course - heading
        mHeadingMode = 2;
        mDriftDeg = c.args.value(0).toDouble();
        startFeed();

    } else if (c.verb == "alt") {
        mAltM = c.args.value(0).toDouble();

    } else if (c.verb == "bat") {
        mBatteryPct = c.args.value(0).toInt();
        startFeed();

    } else if (c.verb == "replay") {
        if (c.args.isEmpty()) fail(c, "needs a raw log path [and a start line]");
        else startReplay(c.args.at(0), qMax(1, c.args.value(1, "1").toInt()),
                         c.args.value(2, "1").toInt());

    } else if (c.verb == "stage") {
        // capture.sh copies the file into the working directory before launch.

    } else if (c.verb == "set" || c.verb == "setlist") {
        // Applied by preconfigure(), before the window existed. Nothing to do.

    } else if (c.verb == "feed") {
        const bool on = c.args.value(0, "on").toLower() != "off";
        if (on) startFeed();
        else if (mFeed) mFeed->stop();

    } else if (c.verb == "key" || c.verb == "hold") {
        const int btn = c.args.value(0).toInt();
        const int key = (c.verb == "key") ? shortKeyFor(btn) : longKeyFor(btn);
        if (key == 0) fail(c, "button must be 1..4");
        else hw.gpioEmulator.keyPressed(key);

    } else if (c.verb == "next" || c.verb == "prev") {
        /* One press per command, re-queueing what is left. Changing page tears
           the old page's widgets down with deleteLater(), and those deletions
           only run once control is back in the event loop -- firing several
           presses inside one command leaves the layout half-built and captures
           a blank page. */
        const int n = qMax(1, c.args.value(0, "1").toInt());
        const int pages = qMax(1, pagesInLayout(DynamicUi::uiFile()));
        const bool fwd = (c.verb == "next");
        hw.gpioEmulator.keyPressed(fwd ? Qt::Key_E : Qt::Key_W);
        mPage = ((mPage - 1 + (fwd ? 1 : -1)) % pages + pages) % pages + 1;
        if (n > 1) {
            Command rest = c;
            rest.args = QStringList() << QString::number(n - 1);
            mCommands.insert(mPc, rest);
        }

    } else if (c.verb == "page") {
        const int want = c.args.value(0).toInt();
        const int pages = pagesInLayout(DynamicUi::uiFile());
        if (want < 1 || pages < 1) {
            fail(c, "cannot resolve the page count of the current layout");
        } else if (want != mPage) {
            // Pages wrap, so walking forward always gets there. One step now,
            // the rest on the next tick -- see the note above.
            hw.gpioEmulator.keyPressed(Qt::Key_E);
            mPage = mPage % pages + 1;
            if (mPage != want) mCommands.insert(mPc, c);
        }

    } else if (c.verb == "shot") {
        if (c.args.isEmpty()) {
            fail(c, "needs an output file name");
        } else {
            QCoreApplication::processEvents();
            const QImage mono = toDevicePixels(composite());
            const QString path = QDir(mOutDir).filePath(c.args.at(0));
            QDir().mkpath(QFileInfo(path).absolutePath());
            if (mono.save(path, "PNG")) {
                ++mShots;
                qInfo().noquote() << "  shot" << path;
            } else {
                fail(c, "could not write " + path);
            }
        }

    } else {
        fail(c, "unknown command");
    }
}


// --- live simulator -------------------------------------------------------

bool DocShooter::simRequested(const QStringList &args)
{
    return args.contains("--sim");
}

void DocShooter::startSim(const QStringList &args)
{
    const int i = args.indexOf("--sim");
    const int port = (i >= 0 && i + 1 < args.size()) ? args.at(i + 1).toInt() : 5900;

    const int f = args.indexOf("--flight");
    const QString flight = (f >= 0 && f + 1 < args.size()) ? args.at(f + 1) : QString();

    const int l = args.indexOf("--line");
    const int line = (l >= 0 && l + 1 < args.size()) ? args.at(l + 1).toInt() : 1;

    new DocShooter(port, flight, qMax(1, line));   // owns itself, lives as long as the app
}

DocShooter::DocShooter(int port, const QString &flight, int startLine)
{
    if (!flight.isEmpty())
        startReplay(flight, startLine, 1);

    mSimServer = new QTcpServer(this);
    connect(mSimServer, &QTcpServer::newConnection, this, &DocShooter::simAccept);

    /* Loopback only. The bridge that fronts this runs beside it; nothing here
       authenticates, so it must never be reachable from outside the host. */
    if (!mSimServer->listen(QHostAddress::LocalHost, quint16(port))) {
        qWarning() << "sim: cannot listen on" << port << mSimServer->errorString();
        QCoreApplication::exit(2);
        return;
    }
    qInfo().noquote() << QString("  sim listening on 127.0.0.1:%1").arg(port);

    mSimClock.start();
    simSendBattery();               // so the gauge is right from the first frame

    mSimBtnTimer = new QTimer(this);
    mSimBtnTimer->setTimerType(Qt::PreciseTimer);
    connect(mSimBtnTimer, &QTimer::timeout, this, &DocShooter::simButtonTick);
    mSimBtnTimer->start(BtnPollMs);

    mSimTimer = new QTimer(this);
    /* Coarse timers are allowed to slide their interval to group wakeups, which
       shows up directly as uneven motion once the frames reach a browser. */
    mSimTimer->setTimerType(Qt::PreciseTimer);
    connect(mSimTimer, &QTimer::timeout, this, &DocShooter::simTick);
    mSimTimer->start(100);            // 10 Hz, the rate the panel itself runs at
}

/* [type][uint32 big-endian length][body] */
void DocShooter::simSend(char type, const QByteArray &body)
{
    if (!mSimClient) return;
    const quint32 n = quint32(body.size());
    char hdr[5] = { type,
                    char((n >> 24) & 0xff), char((n >> 16) & 0xff),
                    char((n >> 8) & 0xff),  char(n & 0xff) };
    mSimClient->write(hdr, 5);
    mSimClient->write(body);
}

void DocShooter::simAccept()
{
    QTcpSocket *s = mSimServer->nextPendingConnection();
    if (!s) return;
    if (mSimClient) {                 // one device, one viewer
        s->disconnectFromHost();
        s->deleteLater();
        return;
    }
    mSimClient = s;
    connect(s, &QTcpSocket::readyRead, this, &DocShooter::simRead);
    connect(s, &QTcpSocket::disconnected, this, [this]() {
        if (mSimClient) mSimClient->deleteLater();
        mSimClient = nullptr;
        mSimPrev.clear();
        // A client that vanishes mid-press must not leave a button stuck down,
        // auto-repeating into an empty room.
        for (SimButton &b : mSimButtons) b = SimButton();
    });

    /* Geometry first, so the client can size its canvas without assuming the
       panel is 300x400 for ever. */
    simSendGeometry(toDevicePixels(composite()));

    mSimPrev.clear();
    mSimSeq = 0;
}

void DocShooter::simRead()
{
    while (mSimClient && mSimClient->canReadLine()) {
        const QString line = QString::fromLatin1(mSimClient->readLine()).trimmed();
        if (line.isEmpty()) continue;
        const QStringList p = line.split(QRegExp("\\s+"), QString::SkipEmptyParts);
        if (p.isEmpty()) continue;
        const QString verb = p.at(0).toLower();
        HardwareManager &hw = HardwareManager::instance();

        if (verb == "down" || verb == "up") {
            simButtonEdge(p.value(1).toInt(), verb == "down");
        } else if (verb == "key" || verb == "hold") {
            /* Kept for anything driving this without edges: one whole press,
               delivered as the instrument would have resolved it. */
            const int btn = p.value(1).toInt();
            const int k = (verb == "key") ? shortKeyFor(btn) : longKeyFor(btn);
            if (k) hw.gpioEmulator.keyPressed(k);
        } else if (verb == "save") {
            /* Settings that only reach the file when the instrument shuts down
               would be lost with a session that ends by being killed. Ask for
               them before that happens. */
            TaskManager::instance().glider.saveSettings();
            AirspaceManager::instance().airspaceThread.saveSettings();
        } else if (verb == "ff") {
            /* Wind forward to a line by actually flying it. Going back means
               starting the log again -- the instrument cannot un-see what it
               has already been told -- and then winding forward from there. */
            const int line = p.value(1).toInt();
            if (line > 0 && !mReplayPath.isEmpty()) {
                if (line < mReplayLine)
                    startReplay(mReplayPath, 1, mReplayRate);
                mFfTarget = line;
                QTimer::singleShot(0, this, &DocShooter::ffStep);
            }
        } else if (verb == "seek") {
            /* Scrubbing reopens the log at the requested line -- the same path
               the session takes when it starts. What the instrument has worked
               out from the flight so far (the trail, the thermal map, the
               averages) belongs to where it was, not where it is going, so it
               is left to rebuild from the new position rather than pretending. */
            const int line = p.value(1).toInt();
            if (line > 0 && !mReplayPath.isEmpty()) {
                startReplay(mReplayPath, line, mReplayRate);
                simRequestUrgent();
            }
        } else if (verb == "rate") {
            mReplayRate = qBound(1, p.value(1).toInt(), 10);
        } else if (verb == "pause") {
            if (mReplayTimer) mReplayTimer->stop();
        } else if (verb == "play") {
            if (mReplayTimer) mReplayTimer->start();
        } else {
            qWarning().noquote() << "sim: unknown command" << line;
        }
    }
}

/* A button press changes the panel at a moment we know exactly, so there is no
   reason to make it wait for the next 10 Hz capture and then sit out the
   browser's smoothing buffer. Grab a frame as soon as the event has been
   handled and mark it urgent; the page shows those the instant they land. The
   buffer stays for the replay, which is continuous motion and needs it. */
void DocShooter::simRequestUrgent()
{
    if (mSimUrgentQueued) return;
    mSimUrgentQueued = true;
    QTimer::singleShot(0, this, [this]() {
        mSimUrgentQueued = false;
        mSimUrgent = true;
        simTick();
    });
}

void DocShooter::simButtonEdge(int button, bool down)
{
    if (button < 1 || button > 4) {
        qWarning() << "sim: button out of range" << button;
        return;
    }
    mSimButtons[button - 1].held = down;
}

/* A transcription of SysGpio::poolTimerTick(). Keeping the same shape -- and the
   same numbers -- is the point: the long press has to land while the button is
   still down, releasing after one must produce nothing, and holding on has to
   repeat faster the longer it is held. Anything reimplemented "equivalently"
   here would drift from the instrument. */
void DocShooter::simButtonTick()
{
    HardwareManager &hw = HardwareManager::instance();

    for (int i = 0; i < 4; ++i) {
        SimButton &b = mSimButtons[i];
        const int number = i + 1;

        if (b.held) {
            if (b.pressTime >= 0)
                b.pressTime += BtnPollMs;

            if (b.pressTime == -1) {
                b.emitCount += BtnPollMs;
                if (b.emitCount < 1000) b.postscaleLimit = 20;
                if (b.emitCount > 1000) b.postscaleLimit = 10;
                if (b.emitCount > 2000) b.postscaleLimit = 5;
                if (b.emitCount > 3000) b.postscaleLimit = 3;
                if (b.postscale++ > b.postscaleLimit) {
                    b.postscale = 0;
                    hw.gpioEmulator.keyRepeated(number);
                    simRequestUrgent();
                }
            }
        } else {
            // Released before the long press matured: that, and only that, is a
            // short press. A release after one has already fired says nothing.
            if (b.pressTime > 0) {
                hw.gpioEmulator.keyPressed(shortKeyFor(number));
                simRequestUrgent();
            }
            b.pressTime = 0;
        }

        if (b.pressTime > BtnLongMs) {
            hw.gpioEmulator.keyPressed(longKeyFor(number));
            simRequestUrgent();
            b.pressTime = -1;
            b.emitCount = 0;
        }
    }
}

/* $GBAT,<voltage*100>,<level%>,<charging> -- the parser dispatches on the
   prefix and does not check the checksum, so none is needed. */
void DocShooter::simSendBattery()
{
    HardwareManager::instance().varioServ.pushFakeData(
        QString("$GBAT,%1,%2,0\r\n").arg(SimBatteryMv100).arg(SimBatteryPercent));
}

/* Where the replay has actually reached. The bridge keeps the clock and the
   page's scrub bar from this rather than from its own arithmetic: only the
   instrument knows how far through the log it really is, and after a catch-up
   the two would otherwise disagree. */
void DocShooter::simSendLine()
{
    QByteArray b;
    QDataStream ds(&b, QIODevice::WriteOnly);
    ds.setByteOrder(QDataStream::BigEndian);
    ds << quint32(mReplayLine);
    simSend('L', b);
}

void DocShooter::simSendGeometry(const QImage &mono)
{
    QByteArray h;
    QDataStream ds(&h, QIODevice::WriteOnly);
    ds.setByteOrder(QDataStream::BigEndian);
    ds << quint32(mono.width()) << quint32(mono.height()) << quint32(mono.bytesPerLine());
    simSend('H', h);
    mSimGeom = QSize(mono.width(), mono.height());
}

void DocShooter::simTick()
{
    if (!mSimClient || mSimClient->state() != QAbstractSocket::ConnectedState)
        return;

    const QImage mono = toDevicePixels(composite());

    /* Choosing a landscape layout swaps the panel's axes under us. Send the new
       geometry before the frame that uses it, or the page keeps unpacking rows
       at the old width and draws noise. */
    if (QSize(mono.width(), mono.height()) != mSimGeom) {
        simSendGeometry(mono);
        mSimPrev.clear();
    }

    const QByteArray cur(reinterpret_cast<const char *>(mono.constBits()),
                         int(mono.sizeInBytes()));

    /* The panel is one bit deep and mostly still, so send what changed rather
       than the frame: an XOR against the last one is nearly all zeroes and
       deflates to almost nothing. A keyframe every five seconds lets a client
       that joined late, or dropped a frame, resynchronise. */
    /* When this frame was drawn, not when it happens to arrive. The browser
       holds a short buffer and presents on these stamps, which is what keeps
       the motion even -- rendering on arrival makes the replay only as smooth
       as the network and the capture jitter allow. */
    QByteArray body;
    const quint32 stamp = quint32(mSimClock.elapsed());
    body.append(char((stamp >> 24) & 0xFF)); body.append(char((stamp >> 16) & 0xFF));
    body.append(char((stamp >>  8) & 0xFF)); body.append(char( stamp        & 0xFF));

    const bool keyframe = mSimPrev.size() != cur.size() || (mSimSeq % 50) == 0;
    const char flags = char((keyframe ? 1 : 0) | (mSimUrgent ? 2 : 0));
    mSimUrgent = false;
    if (keyframe) {
        body.append(flags);
        body.append(qCompress(cur, 6));
    } else {
        QByteArray d(cur.size(), Qt::Uninitialized);
        for (int i = 0; i < cur.size(); ++i)
            d[i] = char(cur.at(i) ^ mSimPrev.at(i));
        body.append(flags);
        body.append(qCompress(d, 6));
    }
    mSimPrev = cur;
    ++mSimSeq;
    simSend('F', body);

    if ((mSimSeq % 5) == 0)
        simSendLine();

    // Repeat it now and then: the instrument treats the battery as something it
    // is told about, and would otherwise age the reading out.
    if ((mSimSeq % 50) == 0)
        simSendBattery();
}

#else   // __ARMEL__ -- nothing of this ships on the device

bool DocShooter::requested(const QStringList &) { return false; }
void DocShooter::preconfigure(const QStringList &) {}
void DocShooter::start(const QStringList &) {}
DocShooter::DocShooter(const QString &, const QString &) {}
DocShooter::DocShooter(int, const QString &, int) {}
bool DocShooter::simRequested(const QStringList &) { return false; }
void DocShooter::startSim(const QStringList &) {}
void DocShooter::simAccept() {}
void DocShooter::simRead() {}
void DocShooter::simTick() {}
void DocShooter::simSendGeometry(const QImage &) {}
void DocShooter::simSendLine() {}
void DocShooter::simSendBattery() {}
bool DocShooter::feedOneSample() { return false; }
void DocShooter::ffStep() {}
void DocShooter::simButtonTick() {}
void DocShooter::simButtonEdge(int, bool) {}
void DocShooter::simRequestUrgent() {}
void DocShooter::simSend(char, const QByteArray &) {}
bool DocShooter::load(const QString &) { return false; }
void DocShooter::schedule(int) {}
void DocShooter::pushGps() {}
void DocShooter::pushSentence(const QString &) {}
void DocShooter::fail(const Command &, const QString &) {}
void DocShooter::step() {}
void DocShooter::feedTick() {}
void DocShooter::startFeed() {}
void DocShooter::stopSources() {}
void DocShooter::startReplay(const QString &, int, int) {}
void DocShooter::replayTick() {}

#endif
