#ifndef DEMOFLIGHTHISTORY_H
#define DEMOFLIGHTHISTORY_H
#include "RawDemoDecoder.h"
#include "Avionics/FlightDataRouter.h"
#include <QVector>
#include <memory>
class CContestMgr;

// Presentation-only state, owned by DemoPresentation, never by a page or LIVE
// calculation manager. UTC identifies GPS epochs; untimestamped GVAR is held in
// recorded order (the existing player's approximate timing), not interpolated.
class DemoFlightHistory : public QObject {
    Q_OBJECT
public:
    static constexpr int MaxPoints = 1200;
    static constexpr qint64 WindowMs = 240000;
    static constexpr qint64 MaxVarioAgeMs = 2000; // approximate recorded scheduling time
    struct Point {
        qint64 utcMs = -1;
        double latitude = 0, longitude = 0, altitudeM = 0, verticalSpeedMps = 0;
    };
    static constexpr qint64 ContestIntervalMs = 5000;
    struct Snapshot {
        FlightSourceToken source;
        bool gpsAltitudeValid = false, olcAvailable = false;
        double gpsAltitudeM = 0, olcDistanceM = 0;
        QVector<Point> olcPoints; // optimized TYPE_FAI_3_TPS, never a raw trail
        bool positionValid = false, courseValid = false, verticalSpeedValid = false;
        double latitude = 0, longitude = 0, courseDegrees = 0, verticalSpeedMps = 0;
        qint64 utcMs = -1;
        QVector<Point> points;
    };
    explicit DemoFlightHistory(FlightDataRouter &router);
    ~DemoFlightHistory() override;
    bool demoActive() const;
    Snapshot snapshot() const;
signals:
    void changed(); // qualified accepted record or immediate invalidation
private:
    friend class DemoPresentation;
    void reset();
    void accept(FlightSourceToken token, quint64 observationId,
                const RawDemoPlayer::Context &context,
                const RawDemoPlayer::Observation &record, const RawDemoDecoder::Snapshot &decoded);
    std::unique_ptr<CContestMgr> mContest;
    qint64 mContestFirstUtc = -1, mContestLastUtc = -1;
    QPointer<FlightDataRouter> mRouter;
    Snapshot mSnapshot;
    qint64 mLastGpsUtc = -1, mLastGvarSourceMs = -1;
};
#endif
