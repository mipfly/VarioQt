#include "RawDemoDecoder.h"
#include <QList>
#include "NavigationUtils/Geo.h"
#include "UnitsUtils/Speed.h"
#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Height.h"

namespace {
using P = RawDemoPlayer;
bool same(const P::Context &a, const P::Context &b) {
    return a.origin == b.origin && a.activation == b.activation && a.epoch == b.epoch
        && a.loop == b.loop && a.mode == b.mode && a.valid == b.valid;
}
}
bool RawDemoDecoder::synchronize(const P::Context &context) {
    if (context.origin != P::Origin::Demo || context.activation < mActivation || context.epoch < mEpoch)
        return false;
    if (context.valid && (!context.activation || !context.epoch
            || (context.mode != P::Mode::Play && context.mode != P::Mode::Seek))) return false;
    if (context.epoch == mEpoch && context.valid) return same(context,mSnapshot.context);
    if (context.activation == mActivation && context.loop < mSnapshot.context.loop) return false;
    mActivation = context.activation; mEpoch = context.epoch;
    mSnapshot = Snapshot(); mSnapshot.context = context; mTimeline = RawDemoRecord::Timeline();
    mBoundary = mHaveRecord = mRmcFix = false; mLastSource = -1;
    return true;
}
RawDemoDecoder::Result RawDemoDecoder::consume(const P::Observation &o) {
    const auto &context = mSnapshot.context;
    if (!context.valid || o.sourceTimeMs < 0 || o.origin != P::Origin::Demo || o.activation != context.activation
            || o.epoch != context.epoch || o.loop != context.loop || o.mode != context.mode) return Result::Rejected;
    if (o.kind == P::Observation::Kind::LoopBoundary || o.kind == P::Observation::Kind::SeekBoundary) {
        if (mBoundary || !o.line.isEmpty()) return Result::Rejected;
        mBoundary = true; return Result::Accepted;
    }
    if (o.kind != P::Observation::Kind::Record || !mBoundary
            || (mHaveRecord && o.recordIndex <= mLastRecord) || o.sourceTimeMs < mLastSource) return Result::Rejected;
    if (context.mode == P::Mode::Seek && o.family == P::Family::Gvar) return Result::Suppressed;
    auto timeline = mTimeline;
    P::Observation admitted;
    if (RawDemoRecord::inspect(o.line,timeline,60000,admitted) != P::Error::None
            || admitted.family != o.family || admitted.recordedUtcMs != o.recordedUtcMs
            || admitted.approximate != o.approximate) return Result::Rejected;
    QByteArray body = o.line.trimmed();
    const int checksum = body.indexOf('*');
    if (checksum >= 0) body.truncate(checksum);
    const auto f = body.split(',');
    auto next = mSnapshot;
    next.sourceTimeMs = o.sourceTimeMs;
    // Only map the fields already consumed by processRMC/processGGA/processGVAR.
    // Use their existing unit/coordinate helpers; no navigation/filter calculations.
    if (o.family == P::Family::Rmc) {
        next.recordedUtcMs = admitted.recordedUtcMs;
        mRmcFix = f[2] == "A";
        next.fixValid = mRmcFix;
        next.coordinateValid = next.gpsAltitudeValid = next.hdopValid = next.geoidValid = false;
        next.speedValid = mRmcFix && !f[7].isEmpty();
        next.courseValid = mRmcFix && next.speedValid && !f[8].isEmpty();
        if (next.speedValid) next.groundSpeedMps = Speed::fromKnots(f[7].toFloat()).value();
        if (next.courseValid) next.courseDegrees = Angle::fromDegrees(f[8].toFloat()).toDegrees();
    } else if (o.family == P::Family::Gga) {
        next.fixValid = mRmcFix && f[6].toInt() > 0;
        next.coordinateValid = next.gpsAltitudeValid = next.fixValid;
        next.hdopValid = next.fixValid && !f[8].isEmpty();
        next.geoidValid = next.fixValid && !f[11].isEmpty();
        if (next.fixValid) {
            next.latitude = Latitude::fromNmeaString(QString::fromLatin1(f[2]),QString::fromLatin1(f[3]));
            next.longitude = Longitude::fromNmeaString(QString::fromLatin1(f[4]),QString::fromLatin1(f[5]));
            next.gpsAltitudeM = Height::fromMeters(f[9].toFloat()).toMeters();
            if (next.hdopValid) next.hdop = f[8].toFloat();
            if (next.geoidValid) next.geoidM = f[11].toFloat();
        }
    } else {
        next.verticalSpeedMps = Speed(f[1].toFloat()/100).value();
        next.barometricAltitudeM = Height::fromMeters(f[2].toInt()).toMeters();
        next.dynamicPressureMbar = f[4].toFloat()/100;
        next.gvarFresh = true;
        // Eligibility only. D2-A never grants production audio permission or outputs audio.
        next.varioAudioEligible = context.mode == P::Mode::Play;
    }
    mSnapshot = next; mTimeline = timeline;
    mHaveRecord = true; mLastRecord = o.recordIndex; mLastSource = o.sourceTimeMs;
    return Result::Accepted;
}
