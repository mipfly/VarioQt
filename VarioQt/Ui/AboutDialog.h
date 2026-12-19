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

#ifndef ABOUTDIALOG_H
#define ABOUTDIALOG_H

#include <QDialog>
#include <QElapsedTimer>
#include <QString>
#include <QVector>

class QLabel;
class QTextEdit;
class QTimer;

/* The About entry opens this page: a live hardware diagnostics section first
   (sensors as the vario board's ESP32 reports them, barometric height and a
   barometer plausibility check, LCD frame sync, GNSS PPS and fix, ESP32 load,
   battery), then every item the old About description showed (application
   version, operating-system version, firmware version, account id, build time,
   vario serial number) plus the build identification (commit, source state,
   UTC build date and time, platform).

   While the page is open the ESP32 is asked for its raw sensor stream
   ($STRAW, renewed every 5 s, stopped on close); everything else comes from
   lines the board sends anyway.

   Portrait: one column, diagnostics then "VarioQt" and "System". Landscape:
   diagnostics on the left, the other two on the right. The values are live (the vario serial number arrives after
   start-up), so they are refreshed while the page is open.
   Up/down scroll one line, button 1 closes, button 4 opens the release notes
   (what the About entry used to open directly). */
class AboutDialog : public QDialog
{
    Q_OBJECT
public:
    static void showAbout();

    /* The text of the two sections; shared with the tests. */
    static QString applicationText();
    static QString systemText();

    /* Parsed vario-board and GNSS state shown by diagnosticsText(). */
    struct Diag {
        // $PRAW,I: sensor checks at the board's boot
        bool infoSeen = false;
        QString imuName;
        bool imuOk = false, baroOk = false;
        int baroInit = -1;
        double baroBootPa = 0;             // first pressure after boot, 0 if not reported
        // $PRAW,D: raw sensors, 10 Hz while streaming
        QElapsedTimer rawAge;
        int acc[3] = {0, 0, 0}, gyro[3] = {0, 0, 0}, mag[3] = {0, 0, 0};
        double pressurePa = 0, temperatureC = 0, rawHeightM = 0;
        QVector<double> pressureHistory;   // last 30 samples (3 s)
        // $GVAR
        QElapsedTimer varAge;
        int baroHeightM = 0;
        double varioMs = 0;
        // $PPERF
        QElapsedTimer perfAge;
        int loopAvgUs = 0, loopMaxUs = 0, overruns = 0, framesPerS = 0;
        bool radioPresent = false;
        // $PADSL,I: GNSS as fed to the ESP32, and its PPS input
        QElapsedTimer statusAge;
        int pps = -1;
        // $GBAT
        QElapsedTimer batAge;
        double batteryV = 0;
        int batteryPct = 0;
        bool charging = false;
        // GGA from the GNSS
        QElapsedTimer ggaAge;
        int ggaQuality = 0, ggaSats = 0;
        double gnssAltM = 0;
        bool gnssAltValid = false;
    };
    static void parseVarioLine(Diag &d, const QString &line);
    static void parseGnssLine(Diag &d, const QString &line);
    static QString diagnosticsText(const Diag &d);

protected:
    void showEvent(QShowEvent *event) Q_DECL_OVERRIDE;
    void hideEvent(QHideEvent *event) Q_DECL_OVERRIDE;

private slots:
    void gpioPressed(int btn);
    void refresh();
    void varioLine(const QString &line);
    void gnssLine(const QString &line);

private:
    explicit AboutDialog(QWidget *parent = nullptr);
    void scrollLines(int lines);

    bool       mLandscape = false;
    QLabel    *mTitle  = nullptr;
    QTextEdit *mLeft   = nullptr;
    QTextEdit *mRight  = nullptr;   // landscape only
    QLabel    *mHint   = nullptr;
    QTimer    *mTimer  = nullptr;
    Diag       mDiag;
    QElapsedTimer mStreamRequested;   // last $STRAW sent
};

#endif // ABOUTDIALOG_H
