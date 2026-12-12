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

#include "ImuCalibration.h"

#include <QPainter>
#include <QFont>
#include <QFontMetrics>

#include "GlobalDefines.h"
#include "Application/ApplicationManager.h"
#include "Hardware/HardwareManager.h"
#include "Nmea/NmeaParserManager.h"
#include "Sound/SoundManager.h"

namespace {
const int Margin = 10;          // screen edge to dialog, like ChangeLog
const int MovedNoticeMs = 2500; // how long "moved" stays up after a restart
const int NoAnswerMs = 5000;    // a board that knows $STC* answers at 2 Hz

/* Order the sides are listed in: the two faces first, they are the obvious
   ones, then the four edges. Values are the ESP32's face numbers. */
const int SideOrder[6] = { 4, 5, 0, 1, 2, 3 };
} // namespace

void ImuCalibration::open(Mode mode)
{
    ImuCalibration *dialog = new ImuCalibration(mode);
    dialog->QDialog::show();
}

ImuCalibration::ImuCalibration(Mode mode, QWidget *parent)
    : QDialog(parent), mMode(mode)
{
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_DeleteOnClose);

    connect(&HardwareManager::instance(), &HardwareManager::gpioPressed,
            this, &ImuCalibration::gpioPressed);
    connect(&NmeaParserManager::instance().parser, &NmeaParser::pcalReceived,
            this, &ImuCalibration::pcalReceived);

    mNoAnswer.setSingleShot(true);
    connect(&mNoAnswer, &QTimer::timeout, this, &ImuCalibration::noAnswer);
}

QString ImuCalibration::faceName(int face)
{
    /* Which physical edge each axis points out of is not mapped yet; the
       ticks show what is left, so axis names are enough meanwhile. */
    switch (face) {
    case 4: return tr("Screen up");
    case 5: return tr("Screen down");
    case 0: return tr("Edge +X");
    case 1: return tr("Edge -X");
    case 2: return tr("Edge +Y");
    case 3: return tr("Edge -Y");
    default: return QString();
    }
}

QString ImuCalibration::failText(const QString &reason)
{
    if (reason == "MOVING")
        return tr("Failed: the unit did not stay still long enough.");
    if (reason == "TIMEOUT")
        return tr("Failed: not all six sides were done in 5 minutes.");
    if (reason == "RANGE")
        return tr("Failed: the result is out of range. Check the sensor.");
    if (reason == "NVS")
        return tr("Failed: could not save the calibration.");
    if (reason == "NOIMU")
        return tr("Failed: no motion sensor found.");
    return tr("Failed: %1").arg(reason);
}

void ImuCalibration::finish(State state, const QString &result)
{
    mNoAnswer.stop();
    mState = state;
    mResult = result;
    SoundManager::instance().playFile(state == Done ? "bell.wav" : "warning.wav");
    update();
}

/* $PCAL,Q,<gyro_set>,<gox>,<goy>,<goz>,<acc_set>,<aox>,<aoy>,<aoz>,<asx>,<asy>,<asz> */
void ImuCalibration::showStored(const QStringList &q)
{
    if (q.count() < 13)
        return;
    QString text;
    if (q.at(2) == "1")
        text += tr("Gyro: calibrated\noffset %1 %2 %3\n").arg(q.at(3), q.at(4), q.at(5));
    else
        text += tr("Gyro: not calibrated\n");
    if (q.at(6) == "1")
        text += tr("Accel: calibrated\noffset %1 %2 %3\nscale %4 %5 %6")
                .arg(q.at(7), q.at(8), q.at(9), q.at(10), q.at(11), q.at(12));
    else
        text += tr("Accel: not calibrated");
    mNoAnswer.stop();
    mState = Done;
    mResult = text;
    update();
}

void ImuCalibration::pcalReceived(const QStringList &f)
{
    if (f.count() < 2)
        return;
    const QString kind = f.at(1);

    if (mMode == Show || mMode == ResetGyro || mMode == ResetAccel) {
        if (kind == "Q")
            showStored(f);
        return;
    }

    if (mState == Done || mState == Failed)
        return;     // the $PCAL,Q after a DONE adds nothing here

    if (kind == "CANCEL") {
        finish(Failed, tr("Cancelled."));
        return;
    }

    const QString step = f.value(2);

    if (mMode == Gyro && kind == "G") {
        mNoAnswer.stop();
        if (step == "RUN" && f.count() >= 5) {
            mState = Running;
            mStill = f.at(3).toInt();
            mStillNeeded = qMax(1, f.at(4).toInt());
        } else if (step == "MOVED") {
            mState = Running;
            mStill = 0;
            mMovedAt.start();
        } else if (step == "DONE" && f.count() >= 6) {
            finish(Done, tr("Gyro calibrated and saved.\nOffsets %1 %2 %3")
                   .arg(f.at(3), f.at(4), f.at(5)));
            return;
        } else if (step == "FAIL") {
            finish(Failed, failText(f.value(3)));
            return;
        }
        update();
    }

    if (mMode == Accel && kind == "A") {
        mNoAnswer.stop();
        if (step == "RUN" && f.count() >= 7) {
            mState = Running;
            mDoneMask = f.at(3).toInt(nullptr, 16);
            mFace = f.at(4).toInt();
            mHoldPct = f.at(5).toInt();
            mIsStill = f.at(6) == "1";
        } else if (step == "GOT" && f.count() >= 5) {
            mState = Running;
            mDoneMask = f.at(3).toInt(nullptr, 16);
            mFace = f.at(4).toInt();
            mHoldPct = 100;
            SoundManager::instance().playFile("bell.wav");
        } else if (step == "DONE" && f.count() >= 9) {
            mDoneMask = 0x3F;
            finish(Done, tr("Accelerometer calibrated and saved.\nOffsets %1 %2 %3\nScale %4 %5 %6")
                   .arg(f.at(3), f.at(4), f.at(5), f.at(6), f.at(7), f.at(8)));
            return;
        } else if (step == "FAIL") {
            finish(Failed, failText(f.value(3)));
            return;
        }
        update();
    }
}

void ImuCalibration::noAnswer()
{
    mState = Failed;
    mResult = tr("No answer from the sensor board.\nIts firmware may be too old for this.");
    update();
}

void ImuCalibration::gpioPressed(int btn)
{
    if (!ApplicationManager::instance().isActiveWidget(this))
        return;
    if (btn == 1)
        close();    // hideEvent cancels a calibration still running
}

void ImuCalibration::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);

    const bool landscape = ApplicationManager::instance().landscapeMode();
    const int  screenW   = landscape ? LCD_HEIGHT : LCD_WIDTH;
    const int  screenH   = landscape ? LCD_WIDTH  : LCD_HEIGHT;
    setFixedSize(screenW - 2 * Margin, screenH - 2 * Margin);
    move(Margin, Margin);

    ApplicationManager::instance().pushNewWidget(this);

    HardwareManager &hw = HardwareManager::instance();
    switch (mMode) {
    case Gyro:       hw.sendVarioCommand("$STCG");   break;
    case Accel:      hw.sendVarioCommand("$STCA");   break;
    case Show:       hw.sendVarioCommand("$STCQ");   break;
    case ResetGyro:  hw.sendVarioCommand("$STCR,G"); break;
    case ResetAccel: hw.sendVarioCommand("$STCR,A"); break;
    }
    mNoAnswer.start(NoAnswerMs);
}

void ImuCalibration::hideEvent(QHideEvent *event)
{
    // Leaving mid-way must not leave the board calibrating on its own.
    if ((mMode == Gyro || mMode == Accel) && (mState == Waiting || mState == Running))
        HardwareManager::instance().sendVarioCommand("$STCX");
    mNoAnswer.stop();
    QDialog::hideEvent(event);
    ApplicationManager::instance().deleteWidget(this);
}

void ImuCalibration::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter p(this);

    QFont font(ApplicationManager::menuFontName());
    font.setPixelSize(qMin(ApplicationManager::menuFontSize(), 18));
    font.setStyleStrategy(QFont::NoAntialias);
    p.setFont(font);
    const QFontMetrics fm(font);
    const int line = fm.height() + 2;
    const int w = width();
    const int h = height();

    p.fillRect(rect(), Qt::white);
    p.setPen(Qt::black);
    p.drawRect(0, 0, w - 1, h - 1);

    // Title bar
    QString title;
    switch (mMode) {
    case Gyro:       title = tr("Gyro calibration"); break;
    case Accel:      title = tr("Accelerometer calibration"); break;
    case Show:       title = tr("Stored calibration"); break;
    case ResetGyro:  title = tr("Reset gyro calibration"); break;
    case ResetAccel: title = tr("Reset accel calibration"); break;
    }
    p.fillRect(0, 0, w, line + 4, Qt::black);
    p.setPen(Qt::white);
    p.drawText(QRect(0, 0, w, line + 4), Qt::AlignCenter, title);

    // Hint bar
    const bool active = (mMode == Gyro || mMode == Accel)
                        && (mState == Waiting || mState == Running);
    p.fillRect(0, h - line - 4, w, line + 4, Qt::black);
    p.drawText(QRect(0, h - line - 4, w, line + 4), Qt::AlignCenter,
               active ? tr("B1 cancel") : tr("B1 close"));

    p.setPen(Qt::black);
    const int x = 8;
    const int bodyW = w - 2 * x;
    int y = line + 10;

    auto text = [&](const QString &s, bool bold = false) {
        QFont f = font;
        f.setBold(bold);
        p.setFont(f);
        const QRect r = p.boundingRect(QRect(x, y, bodyW, h), Qt::TextWordWrap, s);
        p.drawText(QRect(x, y, bodyW, r.height()), Qt::TextWordWrap, s);
        y += r.height() + 2;
        p.setFont(font);
    };
    auto bar = [&](int pct) {
        pct = qBound(0, pct, 100);
        p.drawRect(x, y, bodyW - 1, line);
        p.fillRect(x + 2, y + 2, (bodyW - 4) * pct / 100, line - 3, Qt::black);
        y += line + 6;
    };

    if (mState == Done || mState == Failed) {
        text(mResult, mState == Failed);
        return;
    }
    if (mState == Waiting) {
        text(tr("Starting..."));
        return;
    }

    if (mMode == Gyro) {
        text(tr("Put the unit on a table and do not touch it."));
        y += 4;
        bar(mStill * 100 / mStillNeeded);
        text(tr("Still for %1 of %2 s").arg(mStill).arg(mStillNeeded));
        if (mMovedAt.isValid() && mMovedAt.elapsed() < MovedNoticeMs)
            text(tr("Moved - starting again"), true);
        return;
    }

    // Accelerometer: the six sides with a tick each, the one it rests on
    // now drawn inverted.
    text(tr("Rest the unit still on each side for 3 s:"));
    const int box = line - 6;
    for (int i = 0; i < 6; ++i) {
        const int face = SideOrder[i];
        const bool done = mDoneMask & (1 << face);
        const bool current = face == mFace;
        if (current)
            p.fillRect(x, y, bodyW, line, Qt::black);
        p.setPen(current ? Qt::white : Qt::black);
        p.drawRect(x + 3, y + 3, box, box);
        if (done) {
            p.drawLine(x + 5, y + 3 + box / 2, x + 3 + box / 2, y + 1 + box);
            p.drawLine(x + 3 + box / 2, y + 1 + box, x + 1 + box, y + 5);
        }
        p.drawText(QRect(x + box + 10, y, bodyW - box - 10, line), Qt::AlignVCenter,
                   faceName(face));
        y += line;
    }
    p.setPen(Qt::black);
    y += 4;

    QString hint;
    if (!mIsStill)
        hint = tr("Hold still");
    else if (mFace < 0)
        hint = tr("Not level on a side - straighten it");
    else if (mDoneMask & (1 << mFace))
        hint = tr("Done - turn to the next side");
    else
        hint = tr("Hold it there...");
    if (mFace >= 0 && !(mDoneMask & (1 << mFace)))
        bar(mHoldPct);
    text(hint, true);
}
