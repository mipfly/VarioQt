#include "DemoFlightHistory.h"
#include <cmath>
#include <limits>
#include "LK8000OLC/ContestMgr.h"

constexpr int DemoFlightHistory::MaxPoints;
constexpr qint64 DemoFlightHistory::WindowMs;
constexpr qint64 DemoFlightHistory::MaxVarioAgeMs;
constexpr qint64 DemoFlightHistory::ContestIntervalMs;
DemoFlightHistory::~DemoFlightHistory() = default;
DemoFlightHistory::DemoFlightHistory(FlightDataRouter &router)
    : mContest(new CContestMgr(100,10)), mRouter(&router) {
    connect(&router,&FlightDataRouter::sourceResetRequired,this,[this](quint64) { reset(); },Qt::DirectConnection);
    connect(&router,&FlightDataRouter::sourceStateInvalidated,this,[this](quint64) { reset(); },Qt::DirectConnection);
    connect(&router,&QObject::destroyed,this,[this] { reset(); });
}
bool DemoFlightHistory::demoActive() const {
    return mRouter && mRouter->onOwnerThread()
        && mRouter->transitionToken().origin == FlightSourceOrigin::Demo;
}
DemoFlightHistory::Snapshot DemoFlightHistory::snapshot() const {
    if (!demoActive() || !mRouter->demoPresentationActive()
            || mSnapshot.source.generation != mRouter->transitionToken().generation) return Snapshot();
    return mSnapshot;
}
void DemoFlightHistory::reset() {
    if (!mSnapshot.source.generation && mLastGpsUtc < 0) return;
    mSnapshot = Snapshot(); mLastGpsUtc = mLastGvarSourceMs = -1;
    mContest->ResetSourceState(); mContestFirstUtc = mContestLastUtc = -1;
    emit changed(); // final operation: a direct listener may retire the owner
}
void DemoFlightHistory::accept(FlightSourceToken token, quint64 observationId,
        const RawDemoPlayer::Context &context, const RawDemoPlayer::Observation &record,
        const RawDemoDecoder::Snapshot &s) {
    if (!demoActive() || !mRouter->demoPresentationActive() || token.origin != FlightSourceOrigin::Demo
            || token.generation != mRouter->transitionToken().generation
            || !context.valid || context.mode != RawDemoPlayer::Mode::Play
            || record.kind != RawDemoPlayer::Observation::Kind::Record
            || record.origin != RawDemoPlayer::Origin::Demo || record.mode != context.mode
            || record.activation != context.activation || record.epoch != context.epoch || record.loop != context.loop)
        return;
    const auto stamp = mRouter->frameState().lastCommit;
    if (stamp.source.origin != token.origin || stamp.source.generation != token.generation
            || stamp.observationId != observationId) return;
    if (mSnapshot.source.generation != token.generation) {
        mSnapshot = Snapshot(); mLastGpsUtc = mLastGvarSourceMs = -1;
        mContest->ResetSourceState(); mContestFirstUtc = mContestLastUtc = -1;
        mSnapshot.points.reserve(MaxPoints+1);
    }
    mSnapshot.source = token;
    mSnapshot.positionValid = s.fixValid && s.coordinateValid;
    mSnapshot.latitude = s.latitude; mSnapshot.longitude = s.longitude;
    mSnapshot.courseValid = s.fixValid && s.courseValid;
    mSnapshot.courseDegrees = s.courseDegrees;
    if (record.family == RawDemoPlayer::Family::Gvar) mLastGvarSourceMs = record.sourceTimeMs;
    const float cmps = static_cast<float>(s.verticalSpeedMps)*100.0f;
    mSnapshot.verticalSpeedValid = s.gvarFresh && mLastGvarSourceMs >= 0
        && record.sourceTimeMs >= mLastGvarSourceMs
        && record.sourceTimeMs-mLastGvarSourceMs <= MaxVarioAgeMs
        && std::isfinite(cmps) && double(cmps) >= std::numeric_limits<int>::min()
        && double(cmps) <= std::numeric_limits<int>::max();
    mSnapshot.verticalSpeedMps = s.verticalSpeedMps;
    mSnapshot.utcMs = s.recordedUtcMs;
    mSnapshot.gpsAltitudeValid = s.gpsAltitudeValid && mSnapshot.positionValid;
    mSnapshot.gpsAltitudeM = s.gpsAltitudeM;
    // Same pure contest kernel/default handicap and 10m start-altitude-loss as
    // LIVE OLC, but independently owned. Feed GPS-only (never GVAR-carried GPS),
    // once per >=5 recorded seconds. Its traces compress to 200/100/30 fixes.
    // Restrict altitude span to the kernel's 10km start/finish arithmetic and
    // time span to its <16h TimeDelta contract; no narrowing overflow or fake fix.
    if (record.family == RawDemoPlayer::Family::Gga && mSnapshot.gpsAltitudeValid
            && s.recordedUtcMs >= 0 && s.gpsAltitudeM >= -1000 && s.gpsAltitudeM <= 9000
            && (mContestLastUtc < 0 || s.recordedUtcMs-mContestLastUtc >= ContestIntervalMs)) {
        if (mContestFirstUtc < 0) mContestFirstUtc = s.recordedUtcMs;
        if (s.recordedUtcMs-mContestFirstUtc < 16LL*3600*1000) {
            mContest->Add(new CPointGPS((s.recordedUtcMs/1000)%86400,
                s.latitude,s.longitude,static_cast<short>(s.gpsAltitudeM)));
            mContestLastUtc = s.recordedUtcMs;
            const auto &result = mContest->Result(CContestMgr::TYPE_FAI_3_TPS);
            mSnapshot.olcAvailable = result.Type() == CContestMgr::TYPE_FAI_3_TPS
                && result.Distance() > 0 && result.PointArray().size() >= 3;
            mSnapshot.olcPoints.clear(); mSnapshot.olcDistanceM = 0;
            if (mSnapshot.olcAvailable) {
                mSnapshot.olcDistanceM = result.Distance();
                for (const auto &fix : result.PointArray()) {
                    Point p; p.latitude=fix.Latitude(); p.longitude=fix.Longitude();
                    p.altitudeM=fix.Altitude(); mSnapshot.olcPoints.append(p);
                }
            }
        } else {
            mSnapshot.olcAvailable=false; mSnapshot.olcPoints.clear(); mSnapshot.olcDistanceM=0;
        }
    }
    // First accepted combination of this GPS epoch and current-generation GVAR
    // wins. Extra GVAR cannot inflate the GPS history. No reverse/SEEK points.
    if (mSnapshot.positionValid && s.gpsAltitudeValid && mSnapshot.verticalSpeedValid
            && s.recordedUtcMs >= 0 && s.recordedUtcMs > mLastGpsUtc) {
        Point p; p.utcMs = s.recordedUtcMs; p.latitude = s.latitude; p.longitude = s.longitude;
        p.altitudeM = s.gpsAltitudeM; p.verticalSpeedMps = s.verticalSpeedMps;
        mSnapshot.points.append(p); mLastGpsUtc = p.utcMs;
    }
    int retire = qMax(0,mSnapshot.points.size()-MaxPoints);
    while (retire < mSnapshot.points.size() && s.recordedUtcMs >= 0
            && s.recordedUtcMs-mSnapshot.points[retire].utcMs > WindowMs) ++retire;
    if (retire) mSnapshot.points.remove(0,retire);
    emit changed(); // no writes after a potentially reentrant presentation listener
}
