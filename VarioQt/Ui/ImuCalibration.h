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

#ifndef IMUCALIBRATION_H
#define IMUCALIBRATION_H

#include <QDialog>
#include <QStringList>
#include <QTimer>
#include <QElapsedTimer>

/* Gyro and accelerometer calibration, run by the vario board's ESP32.

   The ESP32 does the whole procedure (stillness and side detection,
   computing, saving to NVS, applying it); this screen only starts it, shows
   what the board reports in its $PCAL lines and cancels it when the pilot
   leaves. Protocol: MipFlyOne docs/SOM_UART_ADSL.md, "IMU calibration".

     $STCG / $STCA   start gyro / accelerometer calibration
     $STCX           cancel; stored values stay as they were
     $STCQ           query stored values -> $PCAL,Q
     $STCR,G|A       erase gyro / accel calibration -> $PCAL,Q

   Button 1 cancels or closes; nothing else is needed. */
class ImuCalibration : public QDialog
{
    Q_OBJECT
public:
    enum Mode
    {
        Gyro,
        Accel,
        Show,           // $STCQ and show the stored values
        ResetGyro,      // $STCR,G, then show
        ResetAccel      // $STCR,A, then show
    };

    static void open(Mode mode);

protected:
    void showEvent(QShowEvent *event) Q_DECL_OVERRIDE;
    void hideEvent(QHideEvent *event) Q_DECL_OVERRIDE;
    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;

private slots:
    void gpioPressed(int btn);
    void pcalReceived(const QStringList &fields);
    void noAnswer();

private:
    explicit ImuCalibration(Mode mode, QWidget *parent = nullptr);

    enum State { Waiting, Running, Done, Failed };

    void finish(State state, const QString &result);
    void showStored(const QStringList &q);
    static QString failText(const QString &reason);
    static QString faceName(int face);

    Mode    mMode;
    State   mState = Waiting;
    QString mResult;        // DONE values, failure reason or stored values

    // Gyro
    int mStill = 0;
    int mStillNeeded = 30;
    QElapsedTimer mMovedAt; // shows "moved" for a moment after a restart

    // Accel
    int  mDoneMask = 0;
    int  mFace = -1;
    int  mHoldPct = 0;
    bool mIsStill = false;

    QTimer mNoAnswer;
};

#endif // IMUCALIBRATION_H
