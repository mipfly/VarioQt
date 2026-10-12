#ifndef FLIGHTANALYTICS_H
#define FLIGHTANALYTICS_H

#include "IGC/IgcReplayReader.h"
#include <QStringList>

// Offline value calculation only. No QObject, LIVE owners, sessions or writes.
class FlightAnalytics
{
public:
    enum class Unit { Seconds, Metres, MetresPerSecond };
    enum class Channel { None, Gnss, Pressure };
    using Datum = IgcReplayReader::AltitudeDatum;

    static IgcReplayReader::Limits conservativeLimits();
    struct FreeDistancePolicy {
        const bool enabled;
        const int maximumCandidates;
        const qint64 maximumPairEvaluations, maximumCoverageEvaluations;
        const qint64 maximumMemoryBytes;
        const double absoluteTargetMeters, relativeTarget;
        explicit FreeDistancePolicy(bool enable = true, int candidates = 512,
            qint64 pairs = 2000000, qint64 coverage = 1000000,
            qint64 memory = 4 * 1024 * 1024, double absoluteTarget = 100,
            double relative = 0.005);
    };
    struct Policy {
        const qint64 trackGapMs;
        const qint64 altitudeGapMs;
        const int minimumWindowSamples;
        const double maximumHorizontalSpeedMps;
        const double maximumAltitudeRateMps;
        const double minimumAltitudeMeters;
        const double maximumAltitudeMeters;
        const IgcReplayReader::Limits readerLimits;
        const qint64 maximumSpanMs;
        const FreeDistancePolicy freeDistancePolicy;
        // Parameters may tighten the documented ceilings, not relax them.
        explicit Policy(qint64 trackGap = 30000, qint64 altitudeGap = 5000,
                        int minimumSamples = 4, double horizontalSpeed = 100,
                        double altitudeRate = 40, double minimumAltitude = -1000,
                        double maximumAltitude = 12000,
                        const IgcReplayReader::Limits &limits = conservativeLimits(),
                        qint64 maximumSpan = 86400000,
                        const FreeDistancePolicy &freePolicy = FreeDistancePolicy());
    };
    struct Metric {
        bool available = false;
        double value = 0; // Meaningful only if available; no display rounding.
        Unit unit = Unit::Metres;
        Channel channel = Channel::None;
        Datum datum = Datum::Unknown;
        bool partial = false;
        QString definition;
        QString unavailableReason = QStringLiteral("Input not calculated");
    };
    struct Diagnostics {
        int rawBRecords = 0;
        int retainedRecords = 0;
        int duplicateTimestamps = 0;
        int invalidFixRecords = 0;
        int validPositionFixes = 0;
        int acceptedTrackSegments = 0;
        int excludedTrackGaps = 0;
        int excludedTrackOutliers = 0;
        int missingGnssHeights = 0;
        int missingPressureHeights = 0;
        int rejectedGnssHeights = 0;
        int rejectedPressureHeights = 0;
        int ambiguousGnssZeros = 0; // Undeclared numeric zero, not confirmed measured.
        int expiredGnssQualityAnchors = 0; // Cross-gap step validation unavailable.
        int expiredPressureQualityAnchors = 0;
        int rateWindows = 0;
        qint64 maximumPositiveGapMs = 0;
        QStringList warnings;
    };
    enum class FreeDistanceStatus {
        Unavailable, ExactEligiblePoints, ApproximateTargetMet, ApproximateLimitReached
    };
    struct RoutePoint {
        int originalIndex;
        qint64 timeMs;
        double latitudeDegrees, longitudeDegrees;
    };
    struct FreeDistanceDetails {
        FreeDistanceStatus status = FreeDistanceStatus::Unavailable;
        QString method = QStringLiteral("ChronologicalOpenDistanceUpTo4Legs-v1");
        QString eligibilityPolicy = QStringLiteral("ContinuousGPSRuns-QuarantineBothOutlierEndpoints");
        QString boundKind = QStringLiteral("Spherical geometric-model bound; floating-point qualified, not a certified interval");
        QString stopReason;
        bool serverEquivalent = false;
        bool formallyCertified = false;
        bool boundsAvailable = false, targetMet = false, relativeGapAvailable = false;
        double lowerBoundMeters = 0, upperBoundMeters = 0, gapMeters = 0;
        double relativeGap = 0, requestedGapMeters = 0;
        double maximumBucketRadiusMeters = 0;
        QVector<RoutePoint> route; // Original retained-reader indices, not raw B ordinals.
        int selectedRunStart = -1, selectedRunEnd = -1;
        int eligiblePoints = 0, quarantinedPoints = 0, invalidPoints = 0;
        int runs = 0, singletonRuns = 0, exactRuns = 0;
        int excludedGaps = 0, excludedNonpositiveTimes = 0, excludedOutlierEdges = 0;
        int maximumCandidatesUsed = 0, refinementStages = 0;
        qint64 edgeEvaluations = 0, pairEvaluations = 0, coverageEvaluations = 0;
        qint64 peakControlledMemoryBytes = 0;
    };
    struct Result {
        bool ok = false; // Successful stable parse; metrics have separate flags.
        QString error;
        QString filename;
        QString policyDescription;
        QDate date; // Missing date does not prevent relative-time calculations.
        IgcReplayReader::AltitudeMetadata gnssMetadata;
        IgcReplayReader::AltitudeMetadata pressureMetadata;
        bool gnssAvailabilityInferred = false;
        bool gnssChannelEstablished = false;
        bool pressureChannelEstablished = false;
        Metric duration, maximumAltitude, maximumAltitudeGain;
        Metric maximumClimb, maximumSink, tracklogLength, freeDistance;
        FreeDistanceDetails freeDistanceDetails;
        qint64 altitudeReferenceTimeMs = -1;
        double altitudeReferenceMeters = 0;
        QString altitudeGainReference;
        Diagnostics diagnostics;
        Result();
    };
    static Result calculate(const QString &historicalFilename, const Policy &policy = Policy());
};

#endif
