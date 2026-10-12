#include "FlightAnalytics.h"
#include <QFileInfo>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <new>

namespace {
using Availability = IgcReplayReader::AltitudeAvailability;
using Sample = IgcReplaySample;
const qint64 WindowMs = 15000;

bool validPolicy(const FlightAnalytics::Policy &p)
{
    const auto limits = FlightAnalytics::conservativeLimits();
    return p.trackGapMs > 0 && p.trackGapMs <= 30000
        && p.altitudeGapMs > 0 && p.altitudeGapMs <= 5000
        && p.minimumWindowSamples >= 4 && p.minimumWindowSamples <= 16
        && std::isfinite(p.maximumHorizontalSpeedMps)
        && p.maximumHorizontalSpeedMps > 0 && p.maximumHorizontalSpeedMps <= 100
        && std::isfinite(p.maximumAltitudeRateMps)
        && p.maximumAltitudeRateMps > 0 && p.maximumAltitudeRateMps <= 40
        && std::isfinite(p.minimumAltitudeMeters) && std::isfinite(p.maximumAltitudeMeters)
        && p.minimumAltitudeMeters >= -1000 && p.maximumAltitudeMeters <= 12000
        && p.minimumAltitudeMeters <= p.maximumAltitudeMeters
        && p.maximumSpanMs > 0 && p.maximumSpanMs <= 86400000
        && p.readerLimits.maxInputBytes > 0 && p.readerLimits.maxInputBytes <= limits.maxInputBytes
        && p.readerLimits.maxRawRecords > 0 && p.readerLimits.maxRawRecords <= limits.maxRawRecords
        && p.readerLimits.maxLineBytes >= 35 && p.readerLimits.maxLineBytes <= limits.maxLineBytes
        && p.readerLimits.maxExtensions >= 0 && p.readerLimits.maxExtensions <= limits.maxExtensions;
}

bool validPosition(const Sample &s) { return s.validity() == Sample::FixValidity::Valid; }
double height(const Sample &s, bool gps)
{
    return gps ? double(s.gpsAltitude().toMeters()) : double(s.pressureAltitude().toMeters());
}
bool hasHeight(const Sample &s, bool gps)
{
    return gps ? s.hasGpsAltitude() : s.hasPressureAltitude();
}
bool boundedHeight(double h, const FlightAnalytics::Policy &p)
{
    return std::isfinite(h) && h >= p.minimumAltitudeMeters && h <= p.maximumAltitudeMeters;
}

// Fixed 6371 km sphere, independent of navigation's mutable distance setting.
// Same model as Coord::distanceSphere, with double precision and boundary clamp.
double horizontalDistance(const Sample &a, const Sample &b)
{
    const double radians = std::acos(-1.0) / 180.0;
    const double latA = a.coord().getLat().toDouble() * radians;
    const double latB = b.coord().getLat().toDouble() * radians;
    const double dLat = latB - latA;
    const double dLon = (b.coord().getLon().toDouble() - a.coord().getLon().toDouble()) * radians;
    double term = std::pow(std::sin(dLat / 2), 2)
        + std::cos(latA) * std::cos(latB) * std::pow(std::sin(dLon / 2), 2);
    term = std::max(0.0, std::min(1.0, term));
    return 6371000.0 * 2 * std::atan2(std::sqrt(term), std::sqrt(1 - term));
}

void available(FlightAnalytics::Metric &metric, double value)
{
    metric.available = true;
    metric.value = value;
    metric.unavailableReason.clear();
}

// Quality uses the last trusted observation, independently of rates()'s runs.
// Rejected/missing/invalid records never clear a short-lived quality anchor.
// Only a genuine gap between numeric A observations expires the anchor.
// Rejections alone cannot expire it; comparisons use elapsed time from trust.
// Across an observation gap, bounded heights restart with explicit diagnostics.
QVector<bool> eligibleHeights(const QVector<Sample> &samples, bool gps, bool established,
                            bool excludeAmbiguousZeros, const FlightAnalytics::Policy &policy,
                            int &rejected, int &expiredAnchors, int &ambiguousZeros)
{
    QVector<bool> eligible(samples.size(), false);
    int trusted = -1, lastObservation = -1;
    for (int i = 0; i < samples.size(); ++i) {
        const auto &s = samples[i];
        if (!validPosition(s) || !hasHeight(s, gps)) continue;
        const double h = height(s, gps);
        if (excludeAmbiguousZeros && h == 0) { ++ambiguousZeros; continue; }
        if (!established) continue;
        if (trusted >= 0 && s.flightTimeMs() - samples[lastObservation].flightTimeMs() > policy.altitudeGapMs) {
            ++expiredAnchors;
            trusted = -1;
        }
        lastObservation = i;
        bool accept = boundedHeight(h, policy);
        if (accept && trusted >= 0) {
            const qint64 dt = s.flightTimeMs() - samples[trusted].flightTimeMs();
            // Equal timestamps can only confirm the same trusted height.
            accept = dt > 0
                ? std::abs(h - height(samples[trusted], gps)) * 1000.0 / double(dt)
                    <= policy.maximumAltitudeRateMps
                : dt == 0 && h == height(samples[trusted], gps);
        }
        if (!accept) { ++rejected; continue; }
        eligible[i] = true;
        trusted = i;
    }
    return eligible;
}

void rates(const QVector<Sample> &samples, const QVector<bool> &eligible, bool gps,
           const FlightAnalytics::Policy &policy, FlightAnalytics::Result &result)
{
    int runStart = 0, left = 0;
    double maximum = 0, minimum = 0;
    for (int i = 0; i < samples.size(); ++i) {
        if (!eligible[i]) { runStart = left = i + 1; continue; }
        if (i > runStart) {
            const qint64 dt = samples[i].flightTimeMs() - samples[i - 1].flightTimeMs();
            if (dt <= 0 || dt > policy.altitudeGapMs) runStart = left = i;
        }
        const qint64 end = samples[i].flightTimeMs(), start = end - WindowMs;
        if (samples[runStart].flightTimeMs() > start) continue;
        while (left < i && samples[left + 1].flightTimeMs() <= start) ++left;
        const bool exact = samples[left].flightTimeMs() == start;
        const int firstMeasured = exact ? left : left + 1;
        if (i - firstMeasured + 1 < policy.minimumWindowSamples) continue;
        // Centered incremental covariance: x lies in [-15,0], avoiding loss
        // of precision with long unwrapped flights. At most 16 measured points
        // per window under the reader's whole-second/duplicate contract.
        int count = 0;
        double meanX = 0, meanH = 0, variance = 0, covariance = 0;
        auto add = [&](double x, double h) {
            ++count;
            const double dx = x - meanX, dh = h - meanH;
            meanX += dx / count; meanH += dh / count;
            variance += dx * (x - meanX);
            covariance += dx * (h - meanH);
        };
        if (!exact) {
            // Interpolate only the window boundary between two eligible points
            // in the same uninterrupted run. No extrapolation or gap filling.
            const double fraction = double(start - samples[left].flightTimeMs())
                / double(samples[left + 1].flightTimeMs() - samples[left].flightTimeMs());
            add(-15, height(samples[left], gps)
                + fraction * (height(samples[left + 1], gps) - height(samples[left], gps)));
        }
        for (int j = firstMeasured; j <= i; ++j)
            add(double(samples[j].flightTimeMs() - end) / 1000.0, height(samples[j], gps));
        if (variance <= 0) continue;
        const double slope = covariance / variance;
        if (!std::isfinite(slope)) continue;
        ++result.diagnostics.rateWindows;
        maximum = std::max(maximum, slope); minimum = std::min(minimum, slope);
    }
    if (result.diagnostics.rateWindows) {
        available(result.maximumClimb, maximum); available(result.maximumSink, minimum);
    } else {
        result.maximumClimb.unavailableReason = result.maximumSink.unavailableReason
            = QStringLiteral("No complete eligible 15-second regression window");
    }
}

// Optimizer storage is POD in one checked arena. No sample copies, pair matrix
// or per-point Qt containers; the returned route has at most five values.
struct FreeRun {
    int first, last;
    double lower, upper;
    bool exact;
};
struct FreeBucket { int first, last, representative; double radius; };
struct FreeState { double score; int count; int indices[5]; };

class FreeArena {
public:
    explicit FreeArena(qint64 bytes)
        : storage(new std::max_align_t[size_t(bytes / sizeof(std::max_align_t))]) {}
    template<class T> T *take(int count) {
        offset += (alignof(T) - offset % alignof(T)) % alignof(T);
        T *p = reinterpret_cast<T *>(reinterpret_cast<unsigned char *>(storage.get()) + offset);
        for (int i = 0; i < count; ++i) new (p + i) T;
        offset += qint64(count) * sizeof(T);
        return p;
    }
    template<class T> static void size(qint64 &bytes, int count) {
        bytes += (alignof(T) - bytes % alignof(T)) % alignof(T);
        bytes += qint64(count) * sizeof(T);
    }
private:
    std::unique_ptr<std::max_align_t[]> storage;
    qint64 offset = 0;
};

bool betterFreeRoute(const FreeState &a, const FreeState &b)
{
    if (a.count == 0) return false;
    if (b.count == 0 || a.score != b.score) return b.count == 0 || a.score > b.score;
    if (a.count != b.count) return a.count < b.count;
    for (int i = 0; i < a.count; ++i)
        if (a.indices[i] != b.indices[i]) return a.indices[i] < b.indices[i];
    return false;
}

// Endpoint-major exact DP: each pair distance is shared by all four layers and
// by the relaxed bound. Strict states never reuse indices; bound states may
// revisit the same bucket (diagonal 2*radius), intentionally relaxing chronology.
FreeState solveFreeBuckets(const QVector<Sample> &samples, const FreeBucket *buckets, int m,
    FreeState *f, double *g, FlightAnalytics::FreeDistanceDetails &details, double &upper)
{
    const double unreachable = -std::numeric_limits<double>::infinity();
    for (int l = 0; l <= 4; ++l) for (int b = 0; b < m; ++b) {
        auto &state = f[l*m+b];
        state = {};
        state.score = l ? unreachable : 0;
        state.count = l ? 0 : 1;
        state.indices[0] = buckets[b].representative;
        g[l*m+b] = l ? unreachable : 0;
    }
    FreeState best = {}; upper = 0;
    for (int b = 0; b < m; ++b) {
        for (int a = 0; a < b; ++a) {
            const double distance = horizontalDistance(samples[buckets[a].representative],
                                                        samples[buckets[b].representative]);
            ++details.pairEvaluations;
            for (int l = 1; l <= 4; ++l) {
                const auto &previous = f[(l-1)*m+a];
                if (previous.count) {
                    FreeState candidate = previous;
                    candidate.score += distance;
                    candidate.indices[candidate.count++] = buckets[b].representative;
                    if (betterFreeRoute(candidate, f[l*m+b])) f[l*m+b] = candidate;
                }
                g[l*m+b] = std::max(g[l*m+b], g[(l-1)*m+a] + distance
                    + buckets[a].radius + buckets[b].radius);
            }
        }
        for (int l = 1; l <= 4; ++l) {
            g[l*m+b] = std::max(g[l*m+b], g[(l-1)*m+b] + 2*buckets[b].radius);
            upper = std::max(upper, g[l*m+b]);
            if (betterFreeRoute(f[l*m+b], best)) best = f[l*m+b];
        }
    }
    ++details.refinementStages;
    details.maximumCandidatesUsed = std::max(details.maximumCandidatesUsed, m);
    return best;
}

void measureFreeBucket(const QVector<Sample> &samples, FreeBucket &bucket,
                       FlightAnalytics::FreeDistanceDetails &details)
{
    bucket.radius = 0;
    for (int i = bucket.first; i <= bucket.last; ++i) {
        ++details.coverageEvaluations;
        bucket.radius = std::max(bucket.radius,
            horizontalDistance(samples[i], samples[bucket.representative]));
    }
    details.maximumBucketRadiusMeters = std::max(details.maximumBucketRadiusMeters, bucket.radius);
}

// Complete child coverage and representative selection are preflighted before
// each split. Count-balanced splits bound hierarchy depth; old representatives
// survive in their child, so the candidate sets are nested.
bool splitFreeBucket(const QVector<Sample> &samples, FreeBucket *buckets, int &m,
    const FlightAnalytics::FreeDistancePolicy &policy, FlightAnalytics::FreeDistanceDetails &details)
{
    int chosen = -1;
    for (int b = 0; b < m; ++b) if (buckets[b].first < buckets[b].last
            && (chosen < 0 || buckets[b].radius > buckets[chosen].radius)) chosen = b;
    if (chosen < 0) return false;
    const auto old = buckets[chosen];
    const int mid = old.first + (old.last - old.first) / 2;
    FreeBucket left = {old.first, mid, old.representative, 0};
    FreeBucket right = {mid+1, old.last, old.representative, 0};
    auto &newChild = old.representative <= mid ? right : left;
    const qint64 work = qint64(old.last - old.first + 1) + newChild.last - newChild.first + 1;
    if (work > policy.maximumCoverageEvaluations - details.coverageEvaluations) return false;
    double farthest = -1;
    for (int i = newChild.first; i <= newChild.last; ++i) {
        ++details.coverageEvaluations;
        const double distance = horizontalDistance(samples[i], samples[old.representative]);
        if (distance > farthest) { farthest = distance; newChild.representative = i; }
    }
    measureFreeBucket(samples, left, details); measureFreeBucket(samples, right, details);
    for (int b = m; b > chosen+1; --b) buckets[b] = buckets[b-1];
    buckets[chosen] = left; buckets[chosen+1] = right; ++m;
    return true;
}

void freeDistanceImpl(const QVector<Sample> &samples, const FlightAnalytics::Policy &analyticsPolicy,
                      FlightAnalytics::Result &result)
{
    const auto &policy = analyticsPolicy.freeDistancePolicy;
    auto &details = result.freeDistanceDetails;
    auto unavailable = [&](const QString &reason) {
        result.freeDistance.unavailableReason = reason; details.stopReason = reason;
    };
    if (!policy.enabled) { unavailable(QStringLiteral("Disabled by policy")); return; }
    if (policy.maximumCandidates < 2 || policy.maximumCandidates > 1024
            || policy.maximumPairEvaluations < 0 || policy.maximumPairEvaluations > 2000000
            || policy.maximumCoverageEvaluations < 0 || policy.maximumCoverageEvaluations > 1000000
            || policy.maximumMemoryBytes < 0 || policy.maximumMemoryBytes > 4*1024*1024
            || !std::isfinite(policy.absoluteTargetMeters) || policy.absoluteTargetMeters < 0
            || policy.absoluteTargetMeters > 100
            || !std::isfinite(policy.relativeTarget) || policy.relativeTarget < 0 || policy.relativeTarget > 0.005) {
        unavailable(QStringLiteral("Invalid free-distance policy")); return;
    }
    const int n = samples.size(), capacity = std::min(n, policy.maximumCandidates);
    qint64 bytes = 0;
    FreeArena::size<unsigned char>(bytes, n);
    FreeArena::size<double>(bytes, n);
    FreeArena::size<FreeRun>(bytes, n/2);
    FreeArena::size<int>(bytes, n/2);
    FreeArena::size<FreeBucket>(bytes, capacity);
    FreeArena::size<FreeState>(bytes, 5*capacity);
    FreeArena::size<double>(bytes, 5*capacity);
    bytes = (bytes + sizeof(std::max_align_t)-1) / sizeof(std::max_align_t) * sizeof(std::max_align_t);
    // Reserve 512 bytes for the at-most-five owned result points and bookkeeping.
    // This controls allocated payload, not allocator/Qt/reader RSS or ARM headroom.
    if (bytes + 512 > policy.maximumMemoryBytes) {
        unavailable(QStringLiteral("Memory limit")); return;
    }
    FreeArena arena(bytes); details.peakControlledMemoryBytes = bytes + 512;
    auto mask = arena.take<unsigned char>(n);
    auto edges = arena.take<double>(n);
    auto runs = arena.take<FreeRun>(n/2);
    auto heap = arena.take<int>(n/2);
    auto buckets = arena.take<FreeBucket>(capacity);
    auto f = arena.take<FreeState>(5*capacity);
    auto g = arena.take<double>(5*capacity);
    for (int i = 0; i < n; ++i) {
        mask[i] = validPosition(samples[i]) ? 1 : 0;
        edges[i] = -1;
        if (!mask[i]) ++details.invalidPoints;
    }
    for (int i = 1; i < n; ++i) {
        if (!validPosition(samples[i-1]) || !validPosition(samples[i])) continue;
        const qint64 dt = samples[i].flightTimeMs() - samples[i-1].flightTimeMs();
        if (dt <= 0) { ++details.excludedNonpositiveTimes; continue; }
        const bool gap = dt > analyticsPolicy.trackGapMs;
        if (gap) ++details.excludedGaps;
        const double distance = horizontalDistance(samples[i-1], samples[i]);
        ++details.edgeEvaluations;
        if (!std::isfinite(distance) || distance*1000.0/double(dt) > analyticsPolicy.maximumHorizontalSpeedMps) {
            mask[i-1] = mask[i] = 2; // Quarantine BOTH endpoints of ORIGINAL edge.
            ++details.excludedOutlierEdges;
        } else if (!gap) edges[i] = distance;
    }
    for (int i = 0; i < n; ++i) {
        if (mask[i] == 1) ++details.eligiblePoints;
        if (mask[i] == 2) ++details.quarantinedPoints;
    }
    result.freeDistance.partial = details.invalidPoints || details.excludedGaps
        || details.excludedNonpositiveTimes || details.excludedOutlierEdges;

    FreeState best = {}; int bestRun = -1, runCount = 0;
    auto retain = [&](const FreeState &route, int r) {
        if (betterFreeRoute(route, best)) { best = route; bestRun = r; }
    };
    int first = -1;
    double path = 0, largestEdge = -1;
    int seedEnd = -1;
    auto finishRun = [&](int last) {
        if (first < 0) return;
        if (last == first) { ++details.singletonRuns; return; }
        const int r = runCount++;
        runs[r] = {first, last, largestEdge, path, last-first == 1};
        FreeState seed = {}; seed.score = largestEdge; seed.count = 2;
        seed.indices[0] = seedEnd-1; seed.indices[1] = seedEnd;
        retain(seed, r); // Known original edge; no new candidate-pair evaluation.
    };
    for (int i = 0; i < n; ++i) {
        if (mask[i] != 1) {
            finishRun(i-1); first = -1; path = 0; largestEdge = -1; continue;
        }
        if (first >= 0 && edges[i] >= 0) {
            path += edges[i];
            if (edges[i] > largestEdge) { largestEdge = edges[i]; seedEnd = i; }
        } else {
            finishRun(i-1); first = i; path = 0; largestEdge = -1;
        }
    }
    finishRun(n-1); details.runs = runCount;
    if (!runCount) { unavailable(QStringLiteral("No eligible chronological two-point run")); return; }

    bool pairLimit = false, coverageLimit = false, candidateLimit = false;
    auto fitsPairs = [&](int m) {
        return qint64(m)*(m-1)/2 <= policy.maximumPairEvaluations - details.pairEvaluations;
    };
    auto solve = [&](int r, int m, bool exact) {
        double upper;
        const auto route = solveFreeBuckets(samples, buckets, m, f, g, details, upper);
        retain(route, r);
        auto &run = runs[r]; run.lower = std::max(run.lower, route.score);
        run.upper = exact ? run.lower : std::max(run.lower, std::min(run.upper, upper));
        run.exact = exact;
    };
    // Small runs are exhaustively solved before tolerance-based pruning. Their
    // pair calls share the same budget with every later run and refinement.
    for (int r = 0; r < runCount; ++r) {
        auto &run = runs[r];
        const int count = run.last-run.first+1;
        if (run.exact || count > 64 || count > capacity) continue;
        if (!fitsPairs(count)) { pairLimit = true; continue; }
        for (int b = 0; b < count; ++b)
            buckets[b] = {run.first+b, run.first+b, run.first+b, 0};
        solve(r, count, true);
    }
    int heapCount = 0;
    for (int r = 0; r < runCount; ++r) if (!runs[r].exact) heap[heapCount++] = r;
    auto compare = [&](int a, int b) {
        return runs[a].upper == runs[b].upper ? runs[a].first > runs[b].first
                                            : runs[a].upper < runs[b].upper;
    };
    std::make_heap(heap, heap+heapCount, compare);
    double cappedUpper = 0;
    auto tolerance = [&]() { return std::max(policy.absoluteTargetMeters, policy.relativeTarget*best.score); };
    while (heapCount) {
        if (std::max(cappedUpper, runs[heap[0]].upper) - best.score <= tolerance()) break;
        std::pop_heap(heap, heap+heapCount, compare);
        const int r = heap[--heapCount]; auto &run = runs[r];
        const int count = run.last-run.first+1, limit = std::min(capacity, count);
        int target = std::min(64, limit), m = 0;
        if (!fitsPairs(target)) { pairLimit = true; cappedUpper = std::max(cappedUpper, run.upper); continue; }
        if (count > policy.maximumCoverageEvaluations-details.coverageEvaluations) {
            coverageLimit = true; cappedUpper = std::max(cappedUpper, run.upper); continue;
        }
        const int mid = run.first + (run.last-run.first)/2;
        buckets[0] = {run.first, mid, run.first, 0};
        buckets[1] = {mid+1, run.last, run.last, 0}; m = 2;
        measureFreeBucket(samples, buckets[0], details); measureFreeBucket(samples, buckets[1], details);
        for (;;) {
            bool complete = true;
            while (m < target) if (!splitFreeBucket(samples, buckets, m, policy, details)) {
                coverageLimit = true; complete = false; break;
            }
            if (!complete) break; // Prior completed bounds remain valid.
            solve(r, m, m == count);
            const double pendingUpper = heapCount ? runs[heap[0]].upper : 0;
            if (std::max(run.upper, std::max(cappedUpper, pendingUpper))-best.score <= tolerance()) break;
            if (run.exact || run.upper <= best.score+tolerance()) break;
            if (m == limit) { candidateLimit = true; break; }
            target = std::min(limit, m*2);
            if (!fitsPairs(target)) { pairLimit = true; break; }
        }
        cappedUpper = std::max(cappedUpper, run.upper);
    }
    double upper = best.score;
    for (int r = 0; r < runCount; ++r) {
        upper = std::max(upper, runs[r].upper);
        if (runs[r].exact) ++details.exactRuns;
    }
    details.lowerBoundMeters = best.score; details.upperBoundMeters = upper;
    details.gapMeters = upper-best.score; details.requestedGapMeters = tolerance();
    details.boundsAvailable = true; details.targetMet = details.gapMeters <= tolerance();
    details.relativeGapAvailable = best.score > 0;
    if (details.relativeGapAvailable) details.relativeGap = details.gapMeters/best.score;
    if (details.exactRuns == runCount) {
        details.status = FlightAnalytics::FreeDistanceStatus::ExactEligiblePoints;
        details.stopReason = QStringLiteral("All eligible runs exhaustively solved");
    } else if (details.targetMet) {
        details.status = FlightAnalytics::FreeDistanceStatus::ApproximateTargetMet;
        details.stopReason = QStringLiteral("Geometric-model approximation target met");
    } else {
        details.status = FlightAnalytics::FreeDistanceStatus::ApproximateLimitReached;
        details.stopReason = pairLimit ? QStringLiteral("Pair evaluation limit")
            : coverageLimit ? QStringLiteral("Coverage evaluation limit")
            : candidateLimit ? QStringLiteral("Candidate limit") : QStringLiteral("Refinement exhausted");
    }
    details.selectedRunStart = runs[bestRun].first; details.selectedRunEnd = runs[bestRun].last;
    details.route.reserve(5);
    for (int j = 0; j < best.count; ++j) {
        const int index = best.indices[j]; const auto &s = samples[index];
        details.route.append({index, s.flightTimeMs(), s.coord().getLat().toDouble(), s.coord().getLon().toDouble()});
    }
    available(result.freeDistance, best.score);
}

void calculateFreeDistance(const QVector<Sample> &samples, const FlightAnalytics::Policy &policy,
                           FlightAnalytics::Result &result)
{
    try { freeDistanceImpl(samples, policy, result); }
    catch (const std::bad_alloc &) {
        result.freeDistance.available = false;
        result.freeDistance.unavailableReason = QStringLiteral("Optimizer allocation failed");
        result.freeDistanceDetails = FlightAnalytics::FreeDistanceDetails();
        result.freeDistanceDetails.stopReason = result.freeDistance.unavailableReason;
    }
}
}

IgcReplayReader::Limits FlightAnalytics::conservativeLimits()
{
    IgcReplayReader::Limits limits;
    limits.maxInputBytes = 8 * 1024 * 1024;
    limits.maxRawRecords = 50000;
    limits.maxLineBytes = 256;
    limits.maxExtensions = 4;
    return limits;
}

FlightAnalytics::FreeDistancePolicy::FreeDistancePolicy(bool enable, int candidates,
    qint64 pairs, qint64 coverage, qint64 memory, double absoluteTarget, double relative)
    : enabled(enable), maximumCandidates(candidates), maximumPairEvaluations(pairs),
      maximumCoverageEvaluations(coverage), maximumMemoryBytes(memory),
      absoluteTargetMeters(absoluteTarget), relativeTarget(relative) {}

FlightAnalytics::Policy::Policy(qint64 trackGap, qint64 altitudeGap, int minimumSamples,
                               double horizontalSpeed, double altitudeRate,
                               double minimumAltitude, double maximumAltitude,
                               const IgcReplayReader::Limits &limits, qint64 maximumSpan,
                               const FreeDistancePolicy &freePolicy)
    : trackGapMs(trackGap), altitudeGapMs(altitudeGap), minimumWindowSamples(minimumSamples),
      maximumHorizontalSpeedMps(horizontalSpeed), maximumAltitudeRateMps(altitudeRate),
      minimumAltitudeMeters(minimumAltitude), maximumAltitudeMeters(maximumAltitude),
      readerLimits(limits), maximumSpanMs(maximumSpan), freeDistancePolicy(freePolicy) {}

FlightAnalytics::Result::Result()
{
    duration.unit = Unit::Seconds;
    duration.definition = QStringLiteral("Elapsed first-to-last valid-position fix (includes gaps)");
    maximumAltitude.channel = maximumAltitudeGain.channel = Channel::Gnss;
    maximumAltitude.definition = QStringLiteral("Maximum eligible GNSS altitude in recorded datum");
    altitudeGainReference = QStringLiteral("First eligible GNSS record; not detected takeoff");
    maximumAltitudeGain.definition = QStringLiteral("Maximum GNSS altitude minus first eligible GNSS altitude, clamped to zero");
    maximumClimb.unit = maximumSink.unit = Unit::MetresPerSecond;
    maximumClimb.definition = QStringLiteral("Maximum positive 15-second least-squares altitude slope");
    maximumSink.definition = QStringLiteral("Most negative 15-second least-squares altitude slope");
    tracklogLength.definition = QStringLiteral("Cumulative eligible horizontal segments; sphere radius 6371000 m");
    freeDistance.definition = QStringLiteral("Maximum chronological open distance over 1 to 4 legs in one eligible GPS run; XContest-inspired, not server scoring");
}

FlightAnalytics::Result FlightAnalytics::calculate(const QString &filename, const Policy &policy)
{
    Result result;
    result.filename = filename;
    if (!validPolicy(policy)) { result.error = QStringLiteral("Invalid or non-conservative calculation policy"); return result; }
    result.policyDescription = QStringLiteral("15 s LS; minimum %1 measured samples; altitude gap %2 ms; track gap %3 ms; horizontal <=%4 m/s; altitude step <=%5 m/s; height [%6,%7] m; limits %8 bytes/%9 records/%10 line bytes/%11 extensions/%12 ms span")
        .arg(policy.minimumWindowSamples).arg(policy.altitudeGapMs).arg(policy.trackGapMs)
        .arg(policy.maximumHorizontalSpeedMps).arg(policy.maximumAltitudeRateMps)
        .arg(policy.minimumAltitudeMeters).arg(policy.maximumAltitudeMeters)
        .arg(policy.readerLimits.maxInputBytes).arg(policy.readerLimits.maxRawRecords)
        .arg(policy.readerLimits.maxLineBytes).arg(policy.readerLimits.maxExtensions).arg(policy.maximumSpanMs);
    const QFileInfo before(filename);
    if (!before.isFile()) { result.error = QStringLiteral("Input is not a historical file"); return result; }
    const qint64 originalSize = before.size();
    const QDateTime originalModified = before.lastModified();
    const QString originalCanonicalPath = before.canonicalFilePath();
    const auto input = IgcReplayReader::readFile(filename, policy.readerLimits);
    if (!input.ok) { result.error = input.error; return result; }
    const QFileInfo after(filename);
    if (!after.isFile() || originalSize != after.size() || originalModified != after.lastModified()
            || originalCanonicalPath != after.canonicalFilePath()) {
        result.error = QStringLiteral("Input changed during calculation read"); return result;
    }
    const auto &samples = input.samples;
    if (samples.last().flightTimeMs() > policy.maximumSpanMs) {
        result.error = QStringLiteral("Recorded span limit exceeded"); return result;
    }
    result.ok = true;
    result.date = input.date;
    result.gnssMetadata = input.gpsAltitudeMetadata;
    result.pressureMetadata = input.pressureAltitudeMetadata;
    auto &diagnostics = result.diagnostics;
    diagnostics.rawBRecords = input.rawBRecords; diagnostics.retainedRecords = samples.size();
    diagnostics.duplicateTimestamps = input.duplicateTimestamps;
    diagnostics.invalidFixRecords = input.invalidFixRecords;
    diagnostics.maximumPositiveGapMs = input.maximumPositiveGapMs;
    if (!input.date.isValid()) diagnostics.warnings << QStringLiteral("UTC date unavailable; relative time retained");
    if (input.invalidFixRecords) diagnostics.warnings << QStringLiteral("Invalid fixes excluded and retained as chain breaks");
    if (input.duplicateTimestamps) diagnostics.warnings << QStringLiteral("Adjacent valid duplicates use the last record");

    result.gnssChannelEstablished = input.gpsAltitudeMetadata.availability == Availability::Recorded;
    // Absent declarations never become measured zeros. For undeclared GNSS,
    // a nonzero bounded A altitude establishes file-level evidence, but zero
    // records remain individually ambiguous. An all-zero channel stays unknown. Pressure requires an explicit header.
    if (input.gpsAltitudeMetadata.availability == Availability::Unspecified) {
        for (const auto &s : samples) {
            if (validPosition(s) && s.hasGpsAltitude() && boundedHeight(height(s, true), policy)
                    && height(s, true) != 0) {
                result.gnssChannelEstablished = result.gnssAvailabilityInferred = true;
                break;
            }
        }
    }
    result.pressureChannelEstablished = input.pressureAltitudeMetadata.availability == Availability::Recorded;
    if (!result.gnssChannelEstablished) diagnostics.warnings << QStringLiteral("GNSS channel absent, invalid or unestablished");
    else if (input.gpsAltitudeMetadata.datum == Datum::Unknown)
        diagnostics.warnings << QStringLiteral("GNSS datum unknown; no MSL or ellipsoid claim");
    if (!result.pressureChannelEstablished) diagnostics.warnings << QStringLiteral("Pressure availability not established; excluded from rates");
    else if (input.pressureAltitudeMetadata.datum == Datum::Unknown)
        diagnostics.warnings << QStringLiteral("Pressure datum unknown; relative slopes only");
    const auto gnss = eligibleHeights(samples, true, result.gnssChannelEstablished,
        input.gpsAltitudeMetadata.availability == Availability::Unspecified, policy,
        diagnostics.rejectedGnssHeights, diagnostics.expiredGnssQualityAnchors, diagnostics.ambiguousGnssZeros);
    int unusedPressureAmbiguities = 0; // Pressure is never inferred.
    const auto pressure = eligibleHeights(samples, false, result.pressureChannelEstablished, false, policy,
        diagnostics.rejectedPressureHeights, diagnostics.expiredPressureQualityAnchors, unusedPressureAmbiguities);
    result.maximumAltitude.datum = result.maximumAltitudeGain.datum = input.gpsAltitudeMetadata.datum;
    result.maximumAltitude.unavailableReason = result.maximumAltitudeGain.unavailableReason
        = QStringLiteral("No eligible established GNSS altitude");
    qint64 firstTime = -1, lastTime = -1;
    double length = 0;
    for (int i = 0; i < samples.size(); ++i) {
        const auto &s = samples[i];
        if (validPosition(s)) {
            ++diagnostics.validPositionFixes;
            if (result.gnssChannelEstablished && !s.hasGpsAltitude()) ++diagnostics.missingGnssHeights;
            if (result.pressureChannelEstablished && !s.hasPressureAltitude()) ++diagnostics.missingPressureHeights;
            if (firstTime < 0) firstTime = s.flightTimeMs();
            lastTime = s.flightTimeMs();
        }
        if (gnss[i]) {
            const double h = height(s, true);
            if (!result.maximumAltitude.available) {
                available(result.maximumAltitude, h);
                result.altitudeReferenceTimeMs = s.flightTimeMs(); result.altitudeReferenceMeters = h;
            } else result.maximumAltitude.value = std::max(result.maximumAltitude.value, h);
        }
        if (i == 0 || !validPosition(samples[i - 1]) || !validPosition(s)) continue;
        const qint64 dt = s.flightTimeMs() - samples[i - 1].flightTimeMs();
        if (dt <= 0) continue;
        if (dt > policy.trackGapMs) { ++diagnostics.excludedTrackGaps; continue; }
        const double distance = horizontalDistance(samples[i - 1], s);
        if (!std::isfinite(distance) || distance * 1000.0 / double(dt) > policy.maximumHorizontalSpeedMps) {
            ++diagnostics.excludedTrackOutliers; continue;
        }
        length += distance; ++diagnostics.acceptedTrackSegments;
    }
    if (firstTime >= 0 && lastTime > firstTime) available(result.duration, double(lastTime - firstTime) / 1000.0);
    else result.duration.unavailableReason = QStringLiteral("Fewer than two distinct valid-position times");
    if (result.maximumAltitude.available)
        available(result.maximumAltitudeGain, std::max(0.0, result.maximumAltitude.value - result.altitudeReferenceMeters));
    if (diagnostics.acceptedTrackSegments) available(result.tracklogLength, length);
    else result.tracklogLength.unavailableReason = QStringLiteral("No eligible consecutive horizontal segment");
    result.tracklogLength.partial = input.invalidFixRecords || diagnostics.excludedTrackGaps || diagnostics.excludedTrackOutliers;
    result.maximumAltitude.partial = result.maximumAltitudeGain.partial = input.invalidFixRecords
        || diagnostics.rejectedGnssHeights || diagnostics.missingGnssHeights
        || diagnostics.ambiguousGnssZeros || diagnostics.expiredGnssQualityAnchors;
    const bool pressureHasData = std::find(pressure.cbegin(), pressure.cend(), true) != pressure.cend();
    const bool gnssHasData = std::find(gnss.cbegin(), gnss.cend(), true) != gnss.cend();
    if (pressureHasData || gnssHasData) {
        const bool gps = !pressureHasData;
        result.maximumClimb.channel = result.maximumSink.channel = gps ? Channel::Gnss : Channel::Pressure;
        result.maximumClimb.datum = result.maximumSink.datum = gps ? input.gpsAltitudeMetadata.datum : input.pressureAltitudeMetadata.datum;
        result.maximumClimb.partial = result.maximumSink.partial = input.invalidFixRecords
            || (gps ? diagnostics.rejectedGnssHeights : diagnostics.rejectedPressureHeights)
            || (gps ? diagnostics.missingGnssHeights : diagnostics.missingPressureHeights)
            || (gps && diagnostics.ambiguousGnssZeros)
            || (gps ? diagnostics.expiredGnssQualityAnchors : diagnostics.expiredPressureQualityAnchors)
            || input.maximumPositiveGapMs > policy.altitudeGapMs;
        rates(samples, gps ? gnss : pressure, gps, policy, result);
    } else result.maximumClimb.unavailableReason = result.maximumSink.unavailableReason
        = QStringLiteral("No eligible established altitude channel for rates");
    if (diagnostics.ambiguousGnssZeros)
        diagnostics.warnings << QStringLiteral("Undeclared GNSS zero heights are ambiguous; excluded from extrema, reference and rates");
    if (diagnostics.expiredGnssQualityAnchors || diagnostics.expiredPressureQualityAnchors)
        diagnostics.warnings << QStringLiteral("Altitude quality anchors expired beyond gap limit; bounded heights restart without cross-gap step validation");
    if (diagnostics.rejectedGnssHeights || diagnostics.rejectedPressureHeights)
        diagnostics.warnings << QStringLiteral("Height bounds/step outliers excluded; rates restart after rejected heights");
    if (result.tracklogLength.partial) diagnostics.warnings << QStringLiteral("Tracklog length is partial; excluded legs were not bridged");
    calculateFreeDistance(samples, policy, result);
    return result;
}
