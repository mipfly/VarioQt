#include "MagCalibrationFit.h"

#include <algorithm>
#include <cmath>

namespace MagCalibrationFit {
namespace {
const double OneG = 4096.0;
const double GyroDps = 1.0 / 32.8;
const double Pi = 3.14159265358979323846;

const int MinSamples = 250;      // 10 s at 25 Hz
const int MinCoverage = 18;      // of 26 directions
const double MaxResidualPct = 6.0;
const double MaxAnisotropy = 1.6;
const int MinStill = 40;
const double MaxDipSpreadDeg = 6.0;
const double MinGyroAgreement = 0.6;
const double MinAxesMargin = 0.15;    // best mapping vs the next one, in agreement

std::vector<Eigen::Vector3d> directions()
{
    std::vector<Eigen::Vector3d> d;
    for (int i = -1; i <= 1; ++i)
        for (int j = -1; j <= 1; ++j)
            for (int k = -1; k <= 1; ++k)
                if (i || j || k)
                    d.push_back(Eigen::Vector3d(i, j, k).normalized());
    return d;
}

// All 48 signed permutation matrices
std::vector<Eigen::Matrix3d> signedPermutations()
{
    static const int perms[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
    std::vector<Eigen::Matrix3d> out;
    for (const auto &p : perms)
        for (int s = 0; s < 8; ++s) {
            Eigen::Matrix3d m = Eigen::Matrix3d::Zero();
            for (int r = 0; r < 3; ++r)
                m(r, p[r]) = (s >> r) & 1 ? -1.0 : 1.0;
            out.push_back(m);
        }
    return out;
}

struct Ellipsoid
{
    bool ok = false;
    Eigen::Vector3d centre;
    Eigen::Matrix3d M;      // symmetric, |M (x - centre)| = 1 on the surface
    double anisotropy = 0;
};

Ellipsoid fitEllipsoid(const std::vector<Eigen::Vector3d> &pts)
{
    Ellipsoid e;
    if (pts.size() < 9)
        return e;
    // Centre and scale the data first: raw counts squared are ~1e7
    Eigen::Vector3d c0 = Eigen::Vector3d::Zero();
    for (const auto &p : pts) c0 += p;
    c0 /= double(pts.size());
    double s = 0;
    for (const auto &p : pts) s = std::max(s, (p - c0).cwiseAbs().maxCoeff());
    if (!(s > 0))
        return e;

    // x^T A x + 2 l^T x = 1  ->  D v = 1
    Eigen::MatrixXd D(pts.size(), 9);
    for (size_t i = 0; i < pts.size(); ++i) {
        const Eigen::Vector3d x = (pts[i] - c0) / s;
        D.row(i) << x(0) * x(0), x(1) * x(1), x(2) * x(2), 2 * x(0) * x(1), 2 * x(0) * x(2), 2 * x(1) * x(2),
                    2 * x(0), 2 * x(1), 2 * x(2);
    }
    const Eigen::VectorXd v = D.colPivHouseholderQr().solve(Eigen::VectorXd::Ones(pts.size()));
    Eigen::Matrix3d A;
    A << v(0), v(3), v(4),
         v(3), v(1), v(5),
         v(4), v(5), v(2);
    const Eigen::Vector3d l(v(6), v(7), v(8));
    if (std::fabs(A.determinant()) < 1e-12)
        return e;
    const Eigen::Vector3d c = -A.inverse() * l;
    const double k = 1.0 + c.dot(A * c);
    if (!(k > 0))
        return e;
    const Eigen::Matrix3d An = A / k;
    Eigen::SelfAdjointEigenSolver<Eigen::Matrix3d> es(An);
    const Eigen::Vector3d ev = es.eigenvalues();
    if (!(ev.minCoeff() > 0))
        return e;   // not an ellipsoid (hyperboloid: far too little coverage)
    const Eigen::Vector3d sq = ev.cwiseSqrt();
    e.anisotropy = sq.maxCoeff() / sq.minCoeff();
    e.M = es.eigenvectors() * sq.asDiagonal() * es.eigenvectors().transpose() / s;
    e.centre = c0 + c * s;
    e.ok = true;
    return e;
}

double stddev(const std::vector<double> &x, double *meanOut = nullptr)
{
    double m = 0;
    for (double v : x) m += v;
    m /= std::max<size_t>(1, x.size());
    double s = 0;
    for (double v : x) s += (v - m) * (v - m);
    if (meanOut) *meanOut = m;
    return std::sqrt(s / std::max<size_t>(1, x.size()));
}
} // namespace

int binOf(const Eigen::Vector3d &v)
{
    static const std::vector<Eigen::Vector3d> dirs = directions();
    int best = 0;
    double bestDot = -2;
    for (int i = 0; i < int(dirs.size()); ++i) {
        const double d = dirs[i].dot(v);
        if (d > bestDot) { bestDot = d; best = i; }
    }
    return best;
}

Eigen::Vector3d roughCenter(const std::vector<Sample> &samples)
{
    if (samples.empty())
        return Eigen::Vector3d::Zero();
    Eigen::Vector3d lo = samples.front().mag, hi = lo;
    for (const Sample &s : samples) {
        lo = lo.cwiseMin(s.mag);
        hi = hi.cwiseMax(s.mag);
    }
    return (lo + hi) / 2.0;
}

int coverage(const std::vector<Sample> &samples, const Eigen::Vector3d &centre, int minPerBin)
{
    int count[CoverageBins] = {};
    for (const Sample &s : samples) {
        const Eigen::Vector3d d = s.mag - centre;
        if (d.norm() > 1e-9)
            ++count[binOf(d)];
    }
    int filled = 0;
    for (int c : count)
        if (c >= minPerBin) ++filled;
    return filled;
}

Result fit(const std::vector<Sample> &samples, const Options &opt)
{
    Result r;
    r.used = int(samples.size());
    if (r.used < MinSamples) { r.reason = "FEW_SAMPLES"; return r; }

    // Ellipsoid, then once more without the outliers
    std::vector<Eigen::Vector3d> pts;
    for (const Sample &s : samples) pts.push_back(s.mag);
    Ellipsoid e = fitEllipsoid(pts);
    if (!e.ok) { r.reason = "NOT_ELLIPSOID"; return r; }
    std::vector<double> res;
    for (const auto &p : pts) res.push_back((e.M * (p - e.centre)).norm() - 1.0);
    const double sigma = stddev(res);
    const double limit = std::max(3.0 * sigma, 0.02);
    std::vector<Sample> kept;
    for (size_t i = 0; i < samples.size(); ++i)
        if (std::fabs(res[i]) <= limit) kept.push_back(samples[i]);
    r.outliers = int(samples.size() - kept.size());
    if (r.outliers > 0 && int(kept.size()) >= MinSamples) {
        pts.clear();
        for (const Sample &s : kept) pts.push_back(s.mag);
        const Ellipsoid e2 = fitEllipsoid(pts);
        if (e2.ok) e = e2;
    } else {
        kept = samples;
        r.outliers = 0;
    }
    r.used = int(kept.size());
    r.b = e.centre;
    r.anisotropy = e.anisotropy;
    r.coverage = coverage(kept, e.centre);
    double sq = 0;
    for (const Sample &s : kept) {
        const double d = (e.M * (s.mag - e.centre)).norm() - 1.0;
        sq += d * d;
    }
    r.residualPct = 100.0 * std::sqrt(sq / kept.size());
    r.fieldUt = std::pow(std::fabs(e.M.determinant()), -1.0 / 3.0) * opt.utPerLsb;

    if (r.coverage < MinCoverage) { r.reason = "COVERAGE"; return r; }
    if (r.anisotropy > MaxAnisotropy) { r.reason = "NOT_ELLIPSOID"; return r; }
    if (r.residualPct > MaxResidualPct) { r.reason = "RESIDUAL"; return r; }

    // Quiet samples, for the dip: unit field . unit "up" = -sin(dip)
    std::vector<Eigen::Vector3d> u, up;
    for (const Sample &s : kept) {
        const double g = s.acc.norm() / OneG;
        if (g > 0.92 && g < 1.08 && s.gyro.norm() * GyroDps < 15.0) {
            u.push_back((e.M * (s.mag - e.centre)).normalized());
            up.push_back(s.acc.normalized());
        }
    }
    r.still = int(u.size());
    if (r.still < MinStill) { r.reason = "NO_STILL"; return r; }

    /* Axis mapping: the one under which the field turns the way the gyro says
       (in the body frame an earth-fixed vector turns by -w x v, compared over
       0.2 s). Only P and -P agree equally; the dip's sign settles that. The
       constant dip alone is not enough: the supply-current wander makes
       several mappings look about as steady (seen on real data). */
    const int Step = 5;
    auto gyroAgreement = [&](const Eigen::Matrix3d &M) {
        double dotSum = 0, n1 = 0, n2 = 0;
        for (size_t i = Step; i < kept.size(); ++i) {
            if (kept[i].seq != kept[i - Step].seq + Step)
                continue;   // a gap (dropped line or outlier) inside the interval
            Eigen::Vector3d w = Eigen::Vector3d::Zero();
            for (size_t j = i - Step; j <= i; ++j) w += kept[j].gyro;
            w *= GyroDps * Pi / 180.0 / (Step + 1);
            const Eigen::Vector3d m0 = M * (kept[i - Step].mag - e.centre), m1 = M * (kept[i].mag - e.centre);
            const Eigen::Vector3d observed = m1 - m0;
            const Eigen::Vector3d predicted = -w.cross((m0 + m1) * 0.5) * opt.samplePeriodS * Step;
            dotSum += observed.dot(predicted);
            n1 += observed.squaredNorm();
            n2 += predicted.squaredNorm();
        }
        return n1 > 0 && n2 > 0 ? dotSum / std::sqrt(n1 * n2) : 0.0;
    };
    struct Score { double gyro; Eigen::Matrix3d P; };
    std::vector<Score> scores;
    for (const Eigen::Matrix3d &P : signedPermutations())
        scores.push_back({gyroAgreement(P * e.M), P});
    std::sort(scores.begin(), scores.end(), [](const Score &a, const Score &b) { return a.gyro > b.gyro; });
    Score best = scores[0];
    double second = -1;
    for (const Score &sc : scores)
        if (!sc.P.isApprox(best.P) && !sc.P.isApprox(-best.P)) { second = sc.gyro; break; }
    r.gyroAgreement = best.gyro;
    r.axesMargin = best.gyro - second;
    if (best.gyro < MinGyroAgreement) { r.reason = "GYRO"; return r; }
    if (r.axesMargin < MinAxesMargin) { r.reason = "AXES"; return r; }
    if (opt.haveKnownAxes) {
        // The board's mapping (either sign) must be the one the data shows
        if (!opt.knownAxes.isApprox(best.P) && !opt.knownAxes.isApprox(-best.P)) { r.reason = "AXES"; return r; }
    }
    // Field down (dip > 0) means field . up < 0
    double meanDot = 0;
    for (size_t i = 0; i < u.size(); ++i) meanDot += (best.P * u[i]).dot(up[i]);
    if ((meanDot < 0 ? +1 : -1) != (opt.dipSign >= 0 ? +1 : -1))
        best.P = -best.P;
    r.axes = best.P;
    r.M = best.P * e.M;
    {
        std::vector<double> dips;
        for (size_t i = 0; i < u.size(); ++i)
            dips.push_back(-std::asin(std::max(-1.0, std::min(1.0, (best.P * u[i]).dot(up[i])))) * 180.0 / Pi);
        double meanDip;
        r.dipSpreadDeg = stddev(dips, &meanDip);
        r.dipDeg = meanDip;
    }
    if (r.dipSpreadDeg > MaxDipSpreadDeg) { r.reason = "DIP_SPREAD"; return r; }

    if (opt.expectedFieldUt > 0 && std::fabs(r.fieldUt / opt.expectedFieldUt - 1.0) > 0.35) {
        r.reason = "FIELD";
        return r;
    }
    if (r.fieldUt < 15 || r.fieldUt > 100) { r.reason = "FIELD"; return r; }
    r.ok = true;
    return r;
}

} // namespace MagCalibrationFit
