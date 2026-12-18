#include "MagCalibration.h"

#include <QFile>
#include <QFont>
#include <QFontMetrics>
#include <QPainter>
#include <cmath>

#include "GlobalDefines.h"
#include "Application/ApplicationManager.h"
#include "Hardware/HardwareManager.h"
#include "Hardware/MagnetometerManager.h"
#include "Sound/SoundManager.h"

namespace {
const int Margin = 10;
const int NoAnswerMs = 5000;          // samples start within ~0.1 s on a board that knows $STMS
const int StreamSeconds = 240;
const int UprightSamples = 50;        // 2 s at 25 Hz
const int MinRotateMs = 25000;
const int MaxRotateMs = 150000;
const int AutoFinishCoverage = 24;    // of 26 directions
const int AutoFinishSamples = 600;
const int MinSamplesForEarlyFinish = 250;
const int EchoTimeoutMs = 5000;
const double OneG = 4096.0;
const double GyroDps = 1.0 / 32.8;
const Eigen::Vector3d ScreenNormal(0, 0, 1);
} // namespace

void MagCalibration::start()
{
    MagCalibration *dialog = new MagCalibration();
    dialog->QDialog::show();
}

MagCalibration::MagCalibration(QWidget *parent) : QDialog(parent)
{
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_DeleteOnClose);

    MagnetometerManager &mag = MagnetometerManager::instance();
    connect(&HardwareManager::instance(), &HardwareManager::gpioPressed, this, &MagCalibration::gpioPressed);
    connect(&mag, &MagnetometerManager::sampleReceived, this, &MagCalibration::sample);
    connect(&mag, &MagnetometerManager::calibrationReport, this, &MagCalibration::calibrationReport);
    connect(&mag, &MagnetometerManager::calibrationRefused, this, &MagCalibration::calibrationRefused);
    mTick.setInterval(250);
    connect(&mTick, &QTimer::timeout, this, &MagCalibration::tick);
}

QString MagCalibration::failText(const std::string &reason)
{
    const QString r = QString::fromStdString(reason);
    if (r == "FEW_SAMPLES") return tr("Not enough data. Keep turning the unit for longer.");
    if (r == "COVERAGE") return tr("Not turned in enough directions. Turn it screen up, screen down and onto every edge.");
    if (r == "NOT_ELLIPSOID") return tr("The data does not look like a magnetic field. Move away from metal and try again.");
    if (r == "RESIDUAL") return tr("The field changed while calibrating (metal, magnets, power cables nearby?).");
    if (r == "NO_STILL") return tr("Turn more slowly, with short pauses.");
    if (r == "DIP_SPREAD") return tr("The field direction was not steady. Move away from metal and try again.");
    if (r == "GYRO") return tr("The gyro does not agree with the magnetometer. Check the sensor board.");
    if (r == "AXES") return tr("Unexpected sensor axes. Check the sensor board.");
    if (r == "FIELD") return tr("The field strength is wrong for this place. Move away from metal and try again.");
    if (r == "REJECTED") return tr("The sensor board refused the calibration.");
    return tr("Failed: %1").arg(r);
}

void MagCalibration::finish(State state, const QString &text)
{
    mState = state;
    mResult = text;
    mTick.stop();
    MagnetometerManager::instance().stopSamples();
    SoundManager::instance().playFile(state == Done ? "bell.wav" : "warning.wav");
    update();
}

void MagCalibration::startRotating()
{
    mState = Rotating;
    mRotating.start();
    SoundManager::instance().playFile("bell.wav");
}

void MagCalibration::sample(const MagCalibrationFit::Sample &s)
{
    if (mState != Waiting && mState != Upright && mState != Rotating)
        return;
    mLastSample.start();
    if (mState == Waiting)
        mState = Upright;

    if (mState == Upright) {
        /* Held as for reading it, top edge up, still: only the direction of
           gravity across the screen is needed, so any tilt from ~25 deg off
           flat to upright will do (sin 25 deg = 0.42 of gravity in the plane) */
        const double g = s.acc.norm() / OneG;
        const bool still = s.gyro.norm() * GyroDps < 8.0;
        const double inPlane = std::hypot(s.acc.x(), s.acc.y()) / s.acc.norm();
        const bool upright = g > 0.9 && g < 1.1 && inPlane > 0.42;
        mUprightCount = still && upright ? mUprightCount + 1 : 0;
        if (mUprightCount >= UprightSamples) {
            Eigen::Vector3d top = s.acc - s.acc.dot(ScreenNormal) * ScreenNormal;
            top.normalize();
            // Measured for the current orientation; keep it as the portrait top
            mTopPortrait = ApplicationManager::instance().landscapeMode() ? Eigen::Vector3d(ScreenNormal.cross(top))
                                                                          : top;
            startRotating();
        }
        return;
    }
    mSamples.push_back(s);
}

void MagCalibration::tick()
{
    if ((mState == Waiting || mState == Upright || mState == Rotating) &&
        (!mLastSample.isValid() ? mSent.elapsed() > NoAnswerMs : mLastSample.elapsed() > NoAnswerMs)) {
        finish(Failed, tr("No data from the sensor board.\nIts firmware may be too old for this."));
        return;
    }
    // The board streams for StreamSeconds per request: keep it going
    if ((mState == Upright || mState == Rotating) && mStreamRenewed.elapsed() > 60000) {
        MagnetometerManager::instance().startSamples(StreamSeconds);
        mStreamRenewed.start();
    }
    if (mState == Rotating) {
        mCoverage = MagCalibrationFit::coverage(mSamples, MagCalibrationFit::roughCenter(mSamples));
        const qint64 t = mRotating.elapsed();
        if ((t > MinRotateMs && mCoverage >= AutoFinishCoverage && int(mSamples.size()) >= AutoFinishSamples)
            || t > MaxRotateMs) {
            compute();
            return;
        }
    }
    if (mState == Sending && mSent.elapsed() > EchoTimeoutMs) {
        finish(Failed, tr("No answer from the sensor board after sending the calibration."));
        return;
    }
    update();
}

void MagCalibration::saveSamples() const
{
    QFile f("magcal-last.csv");
    if (!f.open(QFile::WriteOnly | QFile::Truncate | QFile::Text))
        return;
    f.write(QString("# top %1 %2 %3, ut/lsb %4\nseq,mx,my,mz,ax,ay,az,gx,gy,gz\n")
                .arg(mTopPortrait.x()).arg(mTopPortrait.y()).arg(mTopPortrait.z())
                .arg(MagnetometerManager::instance().utPerLsb()).toLatin1());
    for (const MagCalibrationFit::Sample &s : mSamples)
        f.write(QString("%1,%2,%3,%4,%5,%6,%7,%8,%9,%10\n").arg(s.seq)
                    .arg(s.mag.x()).arg(s.mag.y()).arg(s.mag.z())
                    .arg(s.acc.x()).arg(s.acc.y()).arg(s.acc.z())
                    .arg(s.gyro.x()).arg(s.gyro.y()).arg(s.gyro.z()).toLatin1());
}

void MagCalibration::compute()
{
    MagnetometerManager &mag = MagnetometerManager::instance();
    mag.stopSamples();
    saveSamples();

    MagCalibrationFit::Options o;
    o.utPerLsb = mag.utPerLsb() > 0 ? mag.utPerLsb() : 0.15;
    double fieldUt = 0, dip = 0;
    if (mag.expectedField(&fieldUt, &dip)) {
        o.expectedFieldUt = fieldUt;
        o.dipSign = dip >= 0 ? 1 : -1;
    }
    mFit = MagCalibrationFit::fit(mSamples, o);
    const QString quality = tr("Directions %1/26, fit %2%, dip %3 deg (spread %4), field %5 uT")
                                .arg(mFit.coverage).arg(mFit.residualPct, 0, 'f', 1).arg(mFit.dipDeg, 0, 'f', 0)
                                .arg(mFit.dipSpreadDeg, 0, 'f', 1).arg(mFit.fieldUt, 0, 'f', 0);
    if (!mFit.ok) {
        finish(Failed, failText(mFit.reason) + "\n\n" + quality);
        return;
    }
    mResult = quality;
    mState = Sending;
    mSent.start();
    mag.storeCalibration(mFit, mTopPortrait);
    update();
}

void MagCalibration::calibrationReport(bool set, const QStringList &fields)
{
    Q_UNUSED(fields)
    if (mState != Sending)
        return;
    if (set)
        finish(Done, tr("Compass calibrated and saved.") + "\n\n" + mResult);
    else
        finish(Failed, failText("REJECTED"));
}

void MagCalibration::calibrationRefused(const QString &reason)
{
    if (mState == Sending)
        finish(Failed, failText("REJECTED") + " (" + reason + ")");
}

void MagCalibration::gpioPressed(int btn)
{
    if (!ApplicationManager::instance().isActiveWidget(this))
        return;
    if (btn == 1) {
        close();
        return;
    }
    if (btn == 4) {
        if (mState == Rotating && int(mSamples.size()) >= MinSamplesForEarlyFinish) {
            compute();
        } else if (mState == Failed) {
            // Again, keeping the measured top edge
            mSamples.clear();
            mLastSample.invalidate();
            mSent.start();
            mState = mRotating.isValid() ? Rotating : Waiting;
            if (mState == Rotating)
                mRotating.start();
            mStreamRenewed.start();
            MagnetometerManager::instance().startSamples(StreamSeconds);
            mTick.start();
            update();
        }
    }
}

void MagCalibration::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    const bool landscape = ApplicationManager::instance().landscapeMode();
    const int screenW = landscape ? LCD_HEIGHT : LCD_WIDTH;
    const int screenH = landscape ? LCD_WIDTH : LCD_HEIGHT;
    setFixedSize(screenW - 2 * Margin, screenH - 2 * Margin);
    move(Margin, Margin);
    ApplicationManager::instance().pushNewWidget(this);

    mSent.start(); // "no answer" counts from here until the first sample
    mStreamRenewed.start();
    MagnetometerManager::instance().startSamples(StreamSeconds);
    mTick.start();
}

void MagCalibration::hideEvent(QHideEvent *event)
{
    mTick.stop();
    MagnetometerManager::instance().stopSamples();
    QDialog::hideEvent(event);
    ApplicationManager::instance().deleteWidget(this);
}

void MagCalibration::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter p(this);
    QFont font(ApplicationManager::menuFontName());
    font.setPixelSize(qMin(ApplicationManager::menuFontSize(), 18));
    font.setStyleStrategy(QFont::NoAntialias);
    p.setFont(font);
    const QFontMetrics fm(font);
    const int line = fm.height() + 2;
    const int w = width(), h = height();

    p.fillRect(rect(), Qt::white);
    p.setPen(Qt::black);
    p.drawRect(0, 0, w - 1, h - 1);

    p.fillRect(0, 0, w, line + 4, Qt::black);
    p.setPen(Qt::white);
    p.drawText(QRect(0, 0, w, line + 4), Qt::AlignCenter, tr("Compass calibration"));

    QString hint = tr("B1 cancel");
    if (mState == Rotating && int(mSamples.size()) >= MinSamplesForEarlyFinish)
        hint = tr("B1 cancel   B4 finish");
    else if (mState == Done)
        hint = tr("B1 close");
    else if (mState == Failed)
        hint = tr("B1 close   B4 again");
    p.fillRect(0, h - line - 4, w, line + 4, Qt::black);
    p.drawText(QRect(0, h - line - 4, w, line + 4), Qt::AlignCenter, hint);

    p.setPen(Qt::black);
    const int x = 8, bodyW = w - 2 * x;
    int y = line + 10;
    auto text = [&](const QString &s, bool bold = false) {
        QFont f = font;
        f.setBold(bold);
        p.setFont(f);
        const QRect r = p.boundingRect(QRect(x, y, bodyW, h), Qt::TextWordWrap, s);
        p.drawText(QRect(x, y, bodyW, r.height()), Qt::TextWordWrap, s);
        y += r.height() + 4;
        p.setFont(font);
    };
    auto bar = [&](int pct) {
        pct = qBound(0, pct, 100);
        p.drawRect(x, y, bodyW - 1, line);
        p.fillRect(x + 2, y + 2, (bodyW - 4) * pct / 100, line - 3, Qt::black);
        y += line + 6;
    };

    switch (mState) {
    case Waiting:
        text(tr("Starting..."));
        break;
    case Upright:
        text(tr("Away from metal, cars and power cables."));
        text(tr("Hold the unit in front of you as if reading it, top edge up and tilted towards you, and keep it still."), true);
        bar(mUprightCount * 100 / UprightSamples);
        break;
    case Rotating:
        text(tr("Turn the unit slowly in every direction: screen up, screen down, onto every edge, with short pauses."));
        bar(mCoverage * 100 / AutoFinishCoverage);
        text(tr("Directions %1/%2, %3 s").arg(mCoverage).arg(MagCalibrationFit::CoverageBins)
                 .arg(mRotating.elapsed() / 1000));
        break;
    case Sending:
        text(tr("Saving..."));
        text(mResult);
        break;
    case Done:
    case Failed:
        text(mResult, mState == Failed);
        break;
    }
}
