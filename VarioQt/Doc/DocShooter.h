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

#ifndef DOCSHOOTER_H
#define DOCSHOOTER_H

/* Screenshot capture for the pilot's manual (desktop builds only).

   Run with

       VarioQt -platform offscreen --shots <script> [--outdir <dir>]

   and the application plays the script, pressing buttons and feeding fixes
   through exactly the paths the device uses -- GpioEmulator for the four case
   buttons, LocalServerConnection::pushFakeData for GPS and vario sentences --
   then writes 300x400 PNGs.

   Capture goes through the same threshold Fb2SPIThread applies on its way to
   the ST7306, so a picture in the manual carries the same pixels the pilot is
   looking at, not an anti-aliased desktop approximation of them.

   The script grammar is documented in Manual/RULES.md and in the scripts under
   Manual/tools/shots/. Nothing here is compiled into the ARM image.
*/

#include <QElapsedTimer>
#include <QSize>
#include <QList>
#include <QObject>
#include <QStringList>

class QImage;
class QWidget;

class DocShooter : public QObject
{
    Q_OBJECT
public:
    /* True when the command line asks for a capture run. Cheap, and safe to
       call before the application object exists. */
    static bool requested(const QStringList &args);

    /* Applies the layout and orientation the script asks for, before the main
       window is built. Those two settings are read once while the UI is
       assembled, so a script that sets them from the timeline would be a frame
       too late. Call from main() ahead of constructing mainui. */
    static void preconfigure(const QStringList &args);

    /* Starts playing the script once the event loop is running. Owns itself
       and quits the application when the script ends. */
    static void start(const QStringList &args);

    /* Live simulator. Instead of playing a script the application listens on a
       socket, streams the panel to whatever connects and takes button presses
       back, so a browser can drive a virtual instrument. Enabled with

           --sim <port> [--flight <raw log>] [--line N] [--ui <layout>]

       Frames are the same 1-bit pixels the ST7306 would show, so nothing about
       the simulated device is a re-drawing of the real one. */
    static bool simRequested(const QStringList &args);
    static void startSim(const QStringList &args);

private:
    explicit DocShooter(const QString &scriptPath, const QString &outDir);
    DocShooter(int port, const QString &flight, int startLine);

    struct Command {
        QString verb;
        QStringList args;
        int line;
    };

    QList<Command> mCommands;
    int mPc = 0;
    QString mOutDir;
    int mSettleMs = 260;        // pause after each command, so paints land
    int mShots = 0;
    int mErrors = 0;

    /* Flight state. The feed below pushes it continuously, the way the sensors
       do on the device, and dead-reckons the position forward between fixes.
       Script commands move this state; they do not push sentences themselves.
       One-shot samples are not enough: the vario averages, the thermal
       detector and the flight trail all need a stream to work on, and a single
       $GVAR decays back to zero before anything can be captured. */
    double mLat = 0, mLon = 0;
    double mAltM = 0;
    double mSpeedKmh = 0, mCourseDeg = 0;
    double mClimbMs = 0;
    double mTurnDegPerSec = 0;   // circling rate; 0 flies straight
    int mHeadingMode = 0;      // 0 none, 1 fixed heading, 2 course - drift
    double mHeadingDeg = 0, mDriftDeg = 0;
    double mWindFromDeg = 0, mWindKmh = 0;
    void groundVector(double *kmh, double *deg) const;
    int mBatteryPct = 82;
    int mFixSeconds = 0;
    int mTick = 0;
    int mPage = 1;              // layout page the UI is showing
    bool mHaveFix = false;
    class QTimer *mFeed = nullptr;

    /* Replay of a recorded raw log. Where the synthetic feed above is good
       enough for a page of numbers, anything that draws the shape of the
       flight -- the thermal assistant, the trail, the wind estimate -- reads
       far better from a real one. Played at the rate it was recorded, because
       the averages and the detector are all wall-clock based. */
    class QFile *mReplayFile = nullptr;
    class QTextStream *mReplayStream = nullptr;
    class QTimer *mReplayTimer = nullptr;
    int mReplayRate = 1;        // vario samples consumed per 100 ms tick
    int mReplayLine = 0;        // where in the log the replay has reached

    /* Scrubbing feeds the instrument the flight it skipped rather than dropping
       it somewhere new: the trail, the thermal map, the task and the contest
       are all built from what it has seen, so a jump would arrive with none of
       it. Fed in bites, with the event loop run between them, so the app keeps
       breathing while it catches up. */
    static const int FfChunkSamples = 300;   // 30 s of flight at 10 Hz
    int mFfTarget = 0;                       // log line to reach, 0 when idle
    bool feedOneSample();
    void ffStep();

    static const int FeedMs = 100;      // vario rate, 10 Hz as on the device
    static const int FixEveryTicks = 10; // GPS rate, 1 Hz

    /* Simulator transport. One client at a time: a session is one instance, so
       a second connection would be two people sharing one device. */
    class QTcpServer *mSimServer = nullptr;
    class QTcpSocket *mSimClient = nullptr;
    class QTimer     *mSimTimer  = nullptr;
    QByteArray mSimPrev;          // previous frame, for the XOR diff
    QElapsedTimer mSimClock;      // stamps each frame, so the browser can pace them
    QString mReplayPath;          // so the replay can be reopened to seek

    /* The recorder never wrote $GBAT, so a replayed flight has no battery at
       all and the gauge sits empty. Feed it a steady one: a demo should not
       show a flat instrument, and a draining one would only raise questions the
       simulation cannot answer. */
    static const int SimBatteryPercent = 80;
    /* The gauge does not use the percentage it is told: VarioPower derives it
       from terminal voltage through a curve measured on this hardware, and only
       falls back to the reported level when there is no voltage at all. So send
       the voltage that curve reads as 80% -- 3.908 V -- rather than a plausible
       looking one, which came out at 84%. */
    static const int SimBatteryMv100   = 391;   // 3.91 V = 80.0% on the SOC curve
    void simSendBattery();
    QSize mSimGeom;               // last geometry announced to the client
    void simSendGeometry(const class QImage &mono);
    void simSendLine();

    /* The four case buttons, timed exactly as SysGpio::poolTimerTick() times the
       real ones: a long press fires while the button is still down, and holding
       past it auto-repeats at an accelerating rate. The browser sends only the
       edges -- down and up -- so the feel comes from here, not from guesswork in
       the page. */
    static const int BtnPollMs = 25;    // SysGpio poll interval for buttons 1..3
    static const int BtnLongMs = 300;   // HardwareManager::setLongPressTimeout
    struct SimButton {
        bool held = false;
        int  pressTime = 0;
        int  emitCount = 0;
        int  postscale = 0;
        int  postscaleLimit = 20;
    };
    SimButton  mSimButtons[4];
    class QTimer *mSimBtnTimer = nullptr;
    void simButtonTick();
    void simRequestUrgent();
    bool mSimUrgent = false;         // stamp the next frame as "show me now"
    bool mSimUrgentQueued = false;   // one pending capture is enough
    void simButtonEdge(int button, bool down);
    int        mSimSeq   = 0;
    void simSend(char type, const QByteArray &body);

    bool load(const QString &path);
    void schedule(int ms);

    void startFeed();
    void stopSources();
    void startReplay(const QString &path, int startLine, int rate = 1);
    void pushGps();
    void pushSentence(const QString &body);   // adds the NMEA checksum

    QImage composite() const;
    static QImage toDevicePixels(const QImage &src);
    static QList<QWidget *> visibleTopLevels();

    void fail(const Command &c, const QString &why);

private slots:
    void step();
    void feedTick();
    void replayTick();
    void simAccept();
    void simRead();
    void simTick();
};

#endif // DOCSHOOTER_H
