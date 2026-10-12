#ifndef XCOPTIMIZATION_H
#define XCOPTIMIZATION_H

#include <array>
#include <cstddef>
#include <cstdint>

// Pure C++11 value API. No I/O, clocks, globals, Qt, or retained input pointers.
namespace XcOptimization {

enum class BreakBefore { None, Outage, Hard };
struct Point {
    double latitudeDegrees = 0, longitudeDegrees = 0;
    std::int64_t timeMs = 0; // caller's chronological observation time, not UTC
    std::uint64_t id = 0; // unique, stable; need not be numerically chronological
    BreakBefore breakBefore = BreakBefore::None;
    bool qualified = true; // false is an unconditional barrier, coordinates ignored
};

enum class Category { None, FreeDistance, FreeTriangle, FaiTriangle,
                      ClosedFreeTriangle, ClosedFaiTriangle };
struct ScoringPolicy {
    // Local informational policy, not a claim of XContest server equivalence.
    std::uint32_t version = 1;
    std::array<double, 6> coefficient{{0, 1.00, 1.20, 1.40, 1.40, 1.60}};
    double triangleClosure = 0.20, closedClosure = 0.05, faiMinimumLeg = 0.28;
    double minimumTriangleSideMeters = 0, minimumTrianglePerimeterMeters = 0;
    // Require P - 2*longestSide > slack, plus strictly positive sides/P/D.
    // Geographic routes additionally require a significant unit-vector
    // determinant (great-circle noncollinearity); see implementation envelope.
    double minimumTriangleSlackMeters = 1e-6;
    unsigned maximumFreeChords = 4;
};
struct EligibilityPolicy {
    std::uint32_t version = 1;
    std::int64_t maximumGapMs = 30000;
    bool bridgeMarkedOutages = false;
    std::int64_t maximumBridgedOutageMs = 30000;
    // 0 disables additional speed filtering of caller-qualified input. When
    // enabled, BOTH original adjacent endpoints are quarantined (offline rule).
    double maximumHorizontalSpeedMps = 0;
};
enum class TriangleSolver { GapTable, ExhaustiveReference };
struct Limits {
    std::size_t maximumInputPoints = 50000, maximumCandidates = 128;
    std::uint64_t maximumOperations = 5000000;
    std::uint64_t maximumGeometryEvaluations = 100000;
    std::uint64_t maximumTriangleEvaluations = 1200000;
    std::size_t maximumMemoryBytes = 4 * 1024 * 1024;
    // Reference mode rejects inputs above 20 or maximumCandidates; no reduction.
    TriangleSolver triangleSolver = TriangleSolver::GapTable;
};
struct TriangleValue {
    bool eligible = false;
    Category category = Category::None;
    double perimeterMeters = 0, closingGapMeters = 0, scoringDistanceMeters = 0;
    double coefficient = 0, scorePoints = 0; // RAW comparison score, never rounded
};
struct Route {
    bool available = false;
    Category category = Category::None;
    unsigned pointCount = 0;
    // Free: 2..5 strictly chronological IDs. Triangle: exactly [s,a,b,c,f],
    // s<=a<b<c<=f; equal endpoint/vertex IDs are intentional.
    std::array<std::uint64_t, 5> pointIds{{0, 0, 0, 0, 0}};
    std::array<double, 3> triangleLegMeters{{0, 0, 0}};
    double perimeterMeters = 0, closingGapMeters = 0, scoringDistanceMeters = 0;
    double coefficient = 0, scorePoints = 0;
};
// ExactCandidateSet means complete search on retained candidates, plus the
// separately revalidated incumbent if it did not fit. ALWAYS approximate for
// the full input. ExactFullInput is relative to the declared eligibility/model.
enum class Completeness { Rejected, Interrupted, ExactCandidateSet, ExactFullInput };
enum class StopReason { None, CandidateReduction, InvalidPolicy, InvalidInput,
    InputLimit, MemoryLimit, AllocationFailure, OperationLimit, GeometryLimit,
    TriangleLimit, Cancelled };
struct Counters {
    // Semantic work units: validation/init, sort/search/reduction steps, pair
    // and DP/threshold states, binary64 inverse-add search steps, gap cells,
    // triangle witnesses. Geometry counts distances AND unit-vector conversions.
    // Each geometry/triangle also
    // consumes one operation. Not CPU instructions or elapsed-time guarantees.
    std::uint64_t operations = 0, geometryEvaluations = 0, triangleEvaluations = 0;
    std::size_t controlledMemoryBytes = 0, candidates = 0, eligiblePoints = 0;
};
struct Result {
    Route winner, freeDistance, triangle;
    Completeness completeness = Completeness::Rejected;
    StopReason stopReason = StopReason::None;
    Counters counters;
    std::uint32_t scoringPolicyVersion = 0, eligibilityPolicyVersion = 0;
    std::size_t inputPoints = 0;
    // partialInput flags unqualified/quarantined points or discontinuities,
    // including explicitly permitted bridges; independent of exactness.
    bool hasObservationCutoff = false, partialInput = false, incumbentAccepted = false;
    std::uint64_t observationCutoffId = 0;
    std::int64_t observationCutoffMs = 0;
};
// Called synchronously between bounded work units. Must not throw, block,
// allocate or mutate input/policies. Caller owns context for the whole call.
struct Cancellation { bool (*requested)(void *) = nullptr; void *context = nullptr; };

// Fixed R=6371000m clamped haversine. Invalid coordinates return quiet NaN.
double distanceMeters(const Point &, const Point &);
// Metric-only scoring contract, useful for exact metric-boundary fixtures.
// This cannot establish geographic noncollinearity without vertex positions;
// optimize applies that additional guard to both solvers and incumbents.
TriangleValue evaluateTriangle(const std::array<double, 3> &legs, double gapMeters,
                               const ScoringPolicy & = ScoringPolicy());
// Raw score, distance, category rank, smaller gap, fewer IDs, lexicographic IDs.
bool betterRoute(const Route &, const Route &);

// Input is borrowed for this call only; times must be nonnegative and strictly
// increasing, IDs unique. Unqualified points always break continuity. Hard
// breaks never bridge. An Outage bridges only if enabled and its dt <= the
// explicit bridge limit. None uses maximumGapMs. Invalid input rejects atomically.
// Incumbent is an optional witness ONLY: current coordinates, continuity and
// policy are revalidated/recomputed. Never trust its cached score/category.
// Complete candidate search is exact only on retained points; no global bound.
// Requires IEEE binary64 double, stable floating-point environment, no fast-math.
// Geographic determinant guard uses long double and a componentwise numerical
// envelope assuming ordinary accurate libm; it is not certified across libm or
// target hardware. Numerically unresolved triangles are conservatively refused.
Result optimize(const Point *points, std::size_t count,
                const ScoringPolicy & = ScoringPolicy(),
                const EligibilityPolicy & = EligibilityPolicy(),
                const Limits & = Limits(), Cancellation = Cancellation(),
                const Route *incumbent = nullptr);
}
#endif
