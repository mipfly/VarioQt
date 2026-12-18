#ifndef MAGNETOMETERMANAGER_H
#define MAGNETOMETERMANAGER_H

#include <QElapsedTimer>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <Eigen/Dense>

#include "Utils/MagCalibrationFit.h"

/* The vario board's magnetometer and heading.

   The ESP32 reads the sensor, applies the calibration and computes the
   magnetic heading (tilt-compensated, gyro-stabilised); VarioQt fits the
   calibration (Ui/MagCalibration), turns the heading into a true one with
   the WMM declination and tells the ESP32 which way is "forward". Protocol:
   MipFlyOne docs/SOM_UART_ADSL.md, "Magnetometer".

     $PMAG,I,<ok>,<sensor>,<addr>,<id>,<uT_per_lsb>,<samples_per_s>,<cal_set>,<stream_s>   every 10 s
     $PMAG,S,<n>,<mx>,<my>,<mz>,<ax>,<ay>,<az>,<gx>,<gy>,<gz>   25 Hz after $STMS
     $PMAG,Q,<set>[,<bx>,<by>,<bz>,<m11>..<m33>,<field_uT>,<dip>] after $STMQ / $STCM / $STCR,M
     $PMAG,E,<reason>      a $STCM was refused
     $PHDG,<hdg_x10>,<state>,<field_pct>,<dip_x10>   10 Hz

   Forward: the screen's top edge tilted towards the back of the unit
   (top - normal), so the heading stays defined whether the unit lies flat
   or stands upright facing the pilot. The top edge in the IMU frame is
   measured at the start of each calibration (the "upright" step) and kept in
   settings, for portrait; landscape turns it by 90 degrees. */
class MagnetometerManager : public QObject
{
    Q_OBJECT
public:
    enum HeadingState { NoCalibration = 0, Ok = 1, Disturbed = 2, NoSensor = 3, Vertical = 4, Settling = 5,
                        Unknown = -1 };

    static MagnetometerManager &instance();

    // Board report
    bool infoKnown() const { return mInfoKnown; }
    bool sensorOk() const { return mSensorOk; }
    QString sensorName() const { return mSensorName; }
    double utPerLsb() const { return mUtPerLsb; }
    int samplesPerS() const { return mSamplesPerS; }
    bool boardCalibrated() const { return mBoardCalSet; }

    // Heading
    bool headingAvailable() const;          // fresh, calibrated, defined
    double magneticHeadingDeg() const { return mMagHeading; }
    double trueHeadingDeg() const;          // magnetic + declination (when known)
    bool declinationKnown() const { return mDeclinationKnown; }
    double declinationDeg() const { return mDeclination; }
    HeadingState headingState() const { return mState; }
    int fieldPct() const { return mFieldPct; }
    double dipDeg() const { return mDip; }

    // Expected field here and now (WMM), for the calibration checks
    bool expectedField(double *fieldUt, double *dipDeg) const;

    // Calibration
    void startSamples(int seconds);         // $STMS
    void stopSamples();
    void query();                           // $STMQ
    void clearCalibration();                // $STCR,M (also forgets the settings copy)
    // Sends it ($STCM) and keeps a copy; topPortrait = screen top in the IMU frame
    void storeCalibration(const MagCalibrationFit::Result &result, const Eigen::Vector3d &topPortrait);
    Eigen::Vector3d topPortrait() const { return mTopPortrait; }
    bool topKnown() const { return mTopKnown; }
    // Screen top in the IMU frame for the current orientation
    Eigen::Vector3d topNow() const;

signals:
    void headingChanged();
    void infoChanged();
    void sampleReceived(const MagCalibrationFit::Sample &sample);
    void calibrationReport(bool set, const QStringList &fields); // $PMAG,Q
    void calibrationRefused(const QString &reason);              // $PMAG,E

private slots:
    void pmag(const QStringList &f);
    void phdg(const QStringList &f);
    void updateDeclination();

private:
    MagnetometerManager();
    void sendForward();
    void restoreFromSettingsIfNeeded();
    static QString calibrationSentence(const Eigen::Vector3d &b, const Eigen::Matrix3d &M, double fieldUt, double dipDeg);

    bool mInfoKnown = false, mSensorOk = false, mBoardCalSet = false;
    QString mSensorName;
    double mUtPerLsb = 0;
    int mSamplesPerS = 0;

    double mMagHeading = 0;
    bool mHeadingValid = false;
    HeadingState mState = Unknown;
    int mFieldPct = 0;
    double mDip = 0;
    QElapsedTimer mHeadingAge;

    bool mDeclinationKnown = false;
    double mDeclination = 0;
    double mLat = 0, mLon = 0;
    bool mPositionKnown = false;
    QTimer mDeclinationTimer;

    Eigen::Vector3d mTopPortrait = Eigen::Vector3d(0, 1, 0);
    bool mTopKnown = false;
    bool mRestoreTried = false;
    bool mForwardLandscape = false;     // orientation the last $STMF was sent for
};

#endif // MAGNETOMETERMANAGER_H
