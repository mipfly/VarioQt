// Host test: magnetometer calibration fit on simulated data.
// A unit is turned through random orientations (with still spells) in a
// 48 uT field dipping 60 deg; the magnetometer has a hard-iron offset, a
// soft-iron distortion, noise and its axes swapped/flipped relative to the
// IMU. The fit has to recover all of it, and the tilt-compensated heading
// computed from the result (as the ESP32 does) has to be right.
// Build and run: tests/run-tests.sh
#include "../Utils/MagCalibrationFit.h"

#include <cmath>
#include <cstdio>
#include <random>

using namespace Eigen;
namespace F = MagCalibrationFit;

static const double Pi = 3.14159265358979323846;

static Matrix3d expm(const Vector3d &w) // rotation by vector w (rad)
{
    const double a = w.norm();
    if (a < 1e-12) return Matrix3d::Identity();
    return AngleAxisd(a, w / a).toRotationMatrix();
}

struct Case
{
    const char *name;
    Matrix3d Q;          // IMU body -> sensor axes
    double dipDeg;
    double noiseCounts;
    double driftCounts;  // slow wander like the supply-current effect
    bool expectOk;
    int seconds;
    bool lazy;           // only turned about one axis: must fail
};

static bool run(const Case &c, unsigned seed)
{
    std::mt19937 rng(seed);
    std::normal_distribution<double> n01(0, 1);
    const double ut = 48.0, lsb = 0.15;
    const double dip = c.dipDeg * Pi / 180;
    // Earth frame: x east, y north, z up
    const Vector3d Fe = ut * Vector3d(0, std::cos(dip), -std::sin(dip));
    Matrix3d W = Matrix3d::Identity();
    W(0, 0) = 1.06; W(1, 1) = 0.95; W(0, 1) = W(1, 0) = 0.04; W(1, 2) = W(2, 1) = -0.03;
    const Vector3d bTrue(1650, -1210, 1500); // counts

    std::vector<F::Sample> samples;
    Matrix3d C = expm(Vector3d(0.3, -0.2, 1.0)); // body -> earth
    Vector3d w(0, 0, 0);
    const double dt = 0.04;
    const int n = c.seconds * 25;
    for (int i = 0; i < n; ++i) {
        const double t = i * dt;
        const bool still = std::fmod(t, 6.0) < 1.5;
        if (c.lazy)
            w = Vector3d(0, 0, 0.6);
        else if (still)
            w = 0.9 * w; // settle
        else
            w = 0.97 * w + 0.03 * Vector3d(n01(rng), n01(rng), n01(rng)) * 6.0; // ~45 dps
        C = C * expm(w * dt);
        const Vector3d mb = C.transpose() * Fe;
        const Vector3d drift = c.driftCounts * Vector3d(std::sin(t * 0.5), std::cos(t * 0.37), std::sin(t * 0.23));
        F::Sample s;
        s.seq = i;
        s.mag = (W * (c.Q * mb) / lsb + bTrue + drift + c.noiseCounts * Vector3d(n01(rng), n01(rng), n01(rng)))
                    .array().round();
        s.acc = (C.transpose() * Vector3d(0, 0, 1) * 4096 + 15 * Vector3d(n01(rng), n01(rng), n01(rng))).array().round();
        s.gyro = (w * 180 / Pi * 32.8 + 2 * Vector3d(n01(rng), n01(rng), n01(rng))).array().round();
        samples.push_back(s);
    }

    F::Options o;
    o.utPerLsb = lsb;
    o.dipSign = c.dipDeg >= 0 ? 1 : -1;
    o.expectedFieldUt = ut;
    const F::Result r = F::fit(samples, o);
    std::printf("%-34s ok=%d %-12s cov %2d/26 res %.2f%% dip %.1f (spread %.2f) field %.1f uT axes +%.2f gyro %.2f "
                "used %d still %d out %d\n",
                c.name, r.ok, r.reason.c_str(), r.coverage, r.residualPct, r.dipDeg, r.dipSpreadDeg, r.fieldUt,
                r.axesMargin, r.gyroAgreement, r.used, r.still, r.outliers);
    if (r.ok != c.expectOk) {
        std::printf("  FAIL: expected ok=%d\n", c.expectOk);
        return false;
    }
    if (!r.ok)
        return true;

    // Heading of a forward vector (screen top minus normal) in random orientations
    const Vector3d fwd = Vector3d(0, 1, -1).normalized();
    double worst = 0, sum = 0;
    int k = 0;
    for (int i = 0; i < 2000; ++i) {
        const Matrix3d Cr = expm(Vector3d(n01(rng), n01(rng), n01(rng)) * 2.0);
        const Vector3d fe = Cr * fwd;
        if (std::hypot(fe(0), fe(1)) < 0.3) continue;
        const double truth = std::atan2(fe(0), fe(1));
        const Vector3d raw = (W * (c.Q * (Cr.transpose() * Fe)) / lsb + bTrue).array().round();
        const Vector3d m = r.M * (raw - r.b);
        const Vector3d up = Cr.transpose() * Vector3d(0, 0, 1);
        const Vector3d E = m.cross(up).normalized(), N = up.cross(E);
        const double est = std::atan2(fwd.dot(E), fwd.dot(N));
        double err = std::fabs(std::remainder(est - truth, 2 * Pi)) * 180 / Pi;
        worst = std::max(worst, err);
        sum += err;
        ++k;
    }
    std::printf("  heading error: mean %.2f deg, worst %.2f deg (%d orientations)\n", sum / k, worst, k);
    if (worst > 2.0 + c.driftCounts / 5.0 || std::fabs(r.dipDeg - c.dipDeg) > 2.0 || std::fabs(r.fieldUt - ut) > 3.0) {
        std::printf("  FAIL: heading/dip/field off\n");
        return false;
    }
    return true;
}

int main()
{
    Matrix3d I = Matrix3d::Identity();
    Matrix3d swapXY;  swapXY << 0, 1, 0, 1, 0, 0, 0, 0, -1;        // proper rotation
    Matrix3d mirror;  mirror << 1, 0, 0, 0, -1, 0, 0, 0, 1;        // left-handed sensor
    Matrix3d odd;     odd << 0, 0, -1, 1, 0, 0, 0, -1, 0;
    const Case cases[] = {
        {"identity, clean", I, 60, 1, 0, true, 60, false},
        {"swapped XY, noise 4", swapXY, 60, 4, 0, true, 60, false},
        {"mirrored axes, noise 4", mirror, 60, 4, 0, true, 60, false},
        {"permuted, noise 4, drift 15", odd, 60, 4, 15, true, 60, false},
        {"southern hemisphere", odd, -45, 4, 0, true, 60, false},
        {"too short (8 s)", I, 60, 4, 0, false, 8, false},
        {"only turned about one axis", I, 60, 4, 0, false, 60, true},
    };
    int bad = 0;
    unsigned seed = 1;
    for (const Case &c : cases)
        bad += !run(c, seed++);
    std::printf("magfit: %s\n", bad ? "FAILED" : "ok");
    return bad ? 1 : 0;
}
