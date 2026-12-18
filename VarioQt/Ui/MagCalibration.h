#ifndef MAGCALIBRATION_H
#define MAGCALIBRATION_H

#include <QDialog>
#include <QElapsedTimer>
#include <QTimer>
#include <vector>
#include <Eigen/Dense>

#include "Utils/MagCalibrationFit.h"

/* Magnetometer (compass) calibration.

   The vario board streams raw samples ($STMS -> $PMAG,S at 25 Hz); this
   screen collects them, fits the calibration (Utils/MagCalibrationFit) and
   sends it to the board ($STCM), which stores and applies it and computes
   the heading from then on. See Hardware/MagnetometerManager.h.

   1. Upright: the pilot holds the unit as for reading it, top edge up, for 2 s;
      gravity across the screen shows which IMU axis the top edge is.
   2. Rotate: slowly, in every direction, until enough of them are covered
      (it finishes by itself; button 4 finishes early).
   3. Fit, send, wait for the board to echo the stored values.

   Button 1 cancels or closes, button 4 finishes or retries. The samples of
   the last attempt are kept in magcal-last.csv next to the binary. */
class MagCalibration : public QDialog
{
    Q_OBJECT
public:
    static void start();
    static QString failText(const std::string &reason);

protected:
    void showEvent(QShowEvent *event) Q_DECL_OVERRIDE;
    void hideEvent(QHideEvent *event) Q_DECL_OVERRIDE;
    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;

private slots:
    void gpioPressed(int btn);
    void sample(const MagCalibrationFit::Sample &s);
    void calibrationReport(bool set, const QStringList &fields);
    void calibrationRefused(const QString &reason);
    void tick();

private:
    explicit MagCalibration(QWidget *parent = nullptr);

    enum State { Waiting, Upright, Rotating, Sending, Done, Failed };

    void startRotating();
    void compute();
    void finish(State state, const QString &text);
    void saveSamples() const;

    State mState = Waiting;
    QString mResult;

    std::vector<MagCalibrationFit::Sample> mSamples;
    int mUprightCount = 0;
    Eigen::Vector3d mTopPortrait = Eigen::Vector3d(0, 1, 0);
    int mCoverage = 0;
    QElapsedTimer mRotating;
    QElapsedTimer mLastSample;
    QElapsedTimer mSent;
    QElapsedTimer mStreamRenewed;
    MagCalibrationFit::Result mFit;

    QTimer mTick;
};

#endif // MAGCALIBRATION_H
