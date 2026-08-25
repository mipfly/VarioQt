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

private:
    explicit DocShooter(const QString &scriptPath, const QString &outDir);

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

    static const int FeedMs = 100;      // vario rate, 10 Hz as on the device
    static const int FixEveryTicks = 10; // GPS rate, 1 Hz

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
};

#endif // DOCSHOOTER_H
