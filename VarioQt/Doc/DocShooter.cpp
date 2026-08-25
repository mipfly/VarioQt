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
#include <QTextStream>
#include <QTimer>
#include <QWidget>
#include <QtMath>
#include <algorithm>

#include "Application/ApplicationManager.h"
#include "Application/VarioQSettings.h"
#include "GlobalDefines.h"
#include "Hardware/HardwareManager.h"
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
    pushSentence(QString("$GNRMC,%1,A,%2,%3,%4,%5,%6,,,A")
                     .arg(hms, lat, lon)
                     .arg(mSpeedKmh / 1.852, 0, 'f', 2)
                     .arg(mCourseDeg, 0, 'f', 1)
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

    if (!mReplayTimer) {
        mReplayTimer = new QTimer(this);
        mReplayTimer->setInterval(FeedMs);
        connect(mReplayTimer, &QTimer::timeout, this, &DocShooter::replayTick);
    }
    mReplayTimer->start();

    qInfo().noquote() << QString("  replaying %1 from line %2 at %3x")
                             .arg(path).arg(startLine).arg(mReplayRate);
}

void DocShooter::replayTick()
{
    if (!mReplayStream || mReplayStream->atEnd()) {
        if (mReplayTimer) mReplayTimer->stop();
        return;
    }
    HardwareManager &hw = HardwareManager::instance();

    /* One tick is one vario sample's worth of log. The recorder interleaves
       $GVAR at 10 Hz with GPS at 5 Hz, so consuming up to and including the
       next $GVAR replays at the rate it was flown.

       mReplayRate > 1 consumes that many samples per tick instead, which is
       the only way to reach something built from hours of track -- an OLC
       triangle -- inside a capture run. Everything wall-clock based (the
       averages, the thermal detector) is wrong while it is fast-forwarding,
       so run the last stretch before a shot at rate 1. */
    for (int sample = 0; sample < mReplayRate; ++sample) {
        for (int guard = 0; guard < 64; ++guard) {
            if (mReplayStream->atEnd()) break;
            const QString line = mReplayStream->readLine().trimmed();
            if (line.isEmpty()) continue;

            const bool varioLine = line.startsWith("$GVAR")
                                || line.startsWith("$SVAR")
                                || line.startsWith("$GBAT");
            if (varioLine) hw.varioServ.pushFakeData(line + "\r\n");
            else           hw.gpsServ.pushFakeData(line + "\r\n");

            if (line.startsWith("$GVAR")) break;
        }
        if (mReplayStream->atEnd()) break;
    }
}

void DocShooter::feedTick()
{
    HardwareManager &hw = HardwareManager::instance();

    // Vario at 10 Hz. $GVAR carries cm/s and whole metres MSL.
    hw.varioServ.pushFakeData(QString("$GVAR,%1,%2,24,0,0\r\n")
                                  .arg(int(mClimbMs * 100))
                                  .arg(int(mAltM)));

    if (++mTick % FixEveryTicks) return;

    /* One second of flight. Dead-reckoning the track rather than restating a
       fixed point is what gives the trail, the thermal detector and the
       averages something real to chew on -- a screenshot of a device that has
       been sitting at one coordinate shows dashes in half its boxes. */
    if (mHaveFix) {
        const double dtSec = (FeedMs * FixEveryTicks) / 1000.0;
        const double metres = (mSpeedKmh / 3.6) * dtSec;
        const double rad = qDegreesToRadians(mCourseDeg);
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

#else   // __ARMEL__ -- nothing of this ships on the device

bool DocShooter::requested(const QStringList &) { return false; }
void DocShooter::preconfigure(const QStringList &) {}
void DocShooter::start(const QStringList &) {}
DocShooter::DocShooter(const QString &, const QString &) {}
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
