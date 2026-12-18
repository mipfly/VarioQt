#ifndef MAGCALIBRATIONFIT_H
#define MAGCALIBRATIONFIT_H

#include <Eigen/Dense>
#include <string>
#include <vector>

/* Magnetometer calibration from the samples the vario board streams while the
   pilot turns the unit in every direction ($PMAG,S: raw magnetometer, and the
   calibrated accelerometer and gyro of the same IMU frame).

   Result, as the ESP32 applies it:  m_body = M * (raw - b),  |m_body| = 1

   - b and the soft-iron part of M come from an ellipsoid fit of the raw
     samples (hard iron moves the centre, soft iron squashes the sphere);
   - M also turns the magnetometer's axes into the IMU's. Which of the 48
     axis swaps/sign flips it is comes out of the data: only under the right
     one does the field turn the way the gyro says (an earth-fixed vector
     turns by -w x v in the body frame, the convention the heading filter
     integrates with). The remaining field-reversal ambiguity is settled by
     the dip's sign (down in the northern hemisphere); the dip must also stay
     about the same in every orientation.

   No Qt here, so it can be tested on its own (tests/magfit_test.cpp). */
namespace MagCalibrationFit {

struct Sample
{
    unsigned seq = 0;       // $PMAG,S counter (25 Hz)
    Eigen::Vector3d mag;    // raw counts
    Eigen::Vector3d acc;    // counts, 4096 = 1 g, calibrated
    Eigen::Vector3d gyro;   // counts, 32.8 = 1 dps, calibrated
};

struct Options
{
    double utPerLsb = 0.15;
    int dipSign = +1;               // expected sign of the dip: + north of the magnetic equator
    double expectedFieldUt = 0;     // from the WMM; 0 = unknown
    double samplePeriodS = 0.04;    // between consecutive seq numbers
    bool haveKnownAxes = false;     // the board's mapping, if it is known
    Eigen::Matrix3d knownAxes = Eigen::Matrix3d::Identity();
};

struct Result
{
    bool ok = false;
    std::string reason;             // empty when ok; see failText() in the dialog

    Eigen::Vector3d b = Eigen::Vector3d::Zero();
    Eigen::Matrix3d M = Eigen::Matrix3d::Identity();
    Eigen::Matrix3d axes = Eigen::Matrix3d::Identity(); // chosen signed permutation

    double fieldUt = 0;             // strength seen during the calibration
    double dipDeg = 0;              // + = down
    double residualPct = 0;         // rms of |m_body| - 1
    double dipSpreadDeg = 0;        // std of the dip over the quiet samples
    double gyroAgreement = 0;       // cosine similarity, ~1 = gyro agrees (best mapping)
    double axesMargin = 0;          // best minus next mapping's agreement
    double anisotropy = 0;          // largest / smallest soft-iron axis
    int coverage = 0;               // filled direction bins
    int coverageBins = 26;
    int used = 0, still = 0, outliers = 0;
};

const int CoverageBins = 26;
// Direction bin (0..25) of a vector: nearest of the 26 cube directions.
int binOf(const Eigen::Vector3d &v);
// Midpoints of the per-axis extremes: a rough centre while collecting.
Eigen::Vector3d roughCenter(const std::vector<Sample> &samples);
// Bins holding at least minPerBin samples around centre.
int coverage(const std::vector<Sample> &samples, const Eigen::Vector3d &centre, int minPerBin = 2);

Result fit(const std::vector<Sample> &samples, const Options &options);

}

#endif // MAGCALIBRATIONFIT_H
