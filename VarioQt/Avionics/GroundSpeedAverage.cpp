#include "GroundSpeedAverage.h"
#include "FlightDataRouter.h"
#include <algorithm>
#include <cmath>

GroundSpeedAverage &GroundSpeedAverage::instance()
{
    static GroundSpeedAverage instance;
    return instance;
}

GroundSpeedAverage::GroundSpeedAverage(QObject *parent) : QObject(parent)
{
    bindRouter(FlightDataRouter::instance());
}

void GroundSpeedAverage::bindRouter(FlightDataRouter &router)
{
    if (mRouter == &router) return;
    for (const auto &connection : mConnections) disconnect(connection);
    mConnections.clear(); reset(); mRouter = &router;
    mConnections << connect(&router, &FlightDataRouter::speedSamplePending, this, &GroundSpeedAverage::onSpeed, Qt::DirectConnection);
    mConnections << connect(&router, &FlightDataRouter::fixSignalGood, this, &GroundSpeedAverage::onFixStatus, Qt::DirectConnection);
    mConnections << connect(&router, &FlightDataRouter::sourceFieldUnavailable, this, [this](int field) {
        using F = FlightDataRouter::Field;
        if (field == int(F::Fix) || field == int(F::GroundSpeed)) reset();
    }, Qt::DirectConnection);
    mConnections << connect(&router, &QObject::destroyed, this, [this] { reset(); });
    router.registerResetParticipant("ground-speed-average", this, [this, &router](FlightDataRouter::Token token) {
        if (mRouter == &router) reset();
        router.acknowledgeReset("ground-speed-average", token);
    });
}

GroundSpeedAverage::Result GroundSpeedAverage::average(qint64 windowMs)
{
    return average(windowMs, mObservationTime >= 0 ? mObservationTime : mRouter ? mRouter->nowMs() : -1);
}

void GroundSpeedAverage::onSpeed(qint64 timestampMs, Speed speed)
{
    if (mObservationTime >= 0) return; // typed authority has its own stamped notification
    mPendingSpeed = speed;
    mPendingTimestampMs = timestampMs;
    mHasPendingSpeed = true;
}

void GroundSpeedAverage::onFixStatus(bool valid)
{
    if (mObservationTime >= 0) return;
    if (!valid) {
        reset();
    } else if (mHasPendingSpeed) {
        const Speed speed = mPendingSpeed;
        const qint64 timestampMs = mPendingTimestampMs;
        mHasPendingSpeed = false;
        addSample(timestampMs, speed);
    }
}

void GroundSpeedAverage::reset()
{
    mObservationTime = -1;
    mSamples.clear();
    mHasPendingSpeed = false;
}

void GroundSpeedAverage::requestWindow(qint64 windowMs)
{
    if (windowMs > mRetainedWindowMs)
        mRetainedWindowMs = windowMs;
}

void GroundSpeedAverage::addSample(qint64 timestampMs, Speed speed)
{
    const double value = speed.value();
    if (timestampMs < 0 || !std::isfinite(value) || value < 0.0) {
        reset();
        return;
    }
    if (!mSamples.empty() && mSamples.back().endMs >= 0) {
        if (timestampMs == mSamples.back().endMs) return;
        reset(); // switching support semantics cannot join an old interval
    }
    if (!mSamples.empty()) {
        const qint64 previousMs = mSamples.back().timestampMs;
        if (timestampMs < previousMs || timestampMs - previousMs > MaxSampleGapMs)
            reset();
    }
    if (!mSamples.empty() && timestampMs == mSamples.back().timestampMs) return;
    mSamples.push_back({timestampMs, value});

    const qint64 cutoff = timestampMs - mRetainedWindowMs;
    // Keep the predecessor whose held value crosses the left window boundary.
    while (mSamples.size() > 1 && mSamples[1].timestampMs <= cutoff)
        mSamples.pop_front();
}

GroundSpeedAverage::Result GroundSpeedAverage::average(qint64 windowMs, qint64 nowMs)
{
    Result result;
    if (windowMs <= 0 || nowMs < 0) return result;
    requestWindow(windowMs);
    if (mSamples.empty()) return result;
    const qint64 latestMs = mSamples.back().endMs >= 0 ? mSamples.back().endMs : mSamples.back().timestampMs;
    if (nowMs < latestMs || nowMs - latestMs > MaxSampleGapMs) return result;

    const qint64 startMs = std::max(nowMs - windowMs, mSamples.front().timestampMs);
    const qint64 durationMs = nowMs - startMs;
    result.valid = true;
    if (durationMs == 0) {
        result.metersPerSecond = mSamples.back().metersPerSecond;
        return result;
    }

    double integral = 0.0;
    qint64 covered = 0;
    for (std::size_t i = 0; i < mSamples.size(); ++i) {
        const qint64 beginMs = std::max(startMs, mSamples[i].timestampMs);
        const qint64 endMs = mSamples[i].endMs >= 0 ? std::min(nowMs, mSamples[i].endMs)
            : i + 1 < mSamples.size() ? mSamples[i + 1].timestampMs : nowMs;
        if (endMs > beginMs) {
            covered += endMs - beginMs;
            integral += mSamples[i].metersPerSecond * double(endMs - beginMs);
        }
    }
    if (covered != durationMs) { result.valid = false; return result; }
    result.metersPerSecond = integral / double(durationMs);
    return result;
}

void GroundSpeedAverage::addObservation(qint64 timeMs, Speed speed, qint64 intervalStartMs)
{
    if (intervalStartMs < 0) { addSample(timeMs, speed); mObservationTime = timeMs; return; }
    if (!std::isfinite(speed.value()) || speed.value() < 0 || intervalStartMs >= timeMs
            || intervalStartMs < 0 || timeMs - intervalStartMs > MaxSampleGapMs) { reset(); return; }
    if (!mSamples.empty()) {
        const auto &last = mSamples.back();
        if (last.endMs == timeMs) return;
        if (last.endMs != intervalStartMs) reset();
    }
    mSamples.push_back({intervalStartMs, speed.value(), timeMs});
    mObservationTime = timeMs;
    while (mSamples.size() > 1 && mSamples[1].timestampMs <= timeMs - mRetainedWindowMs)
        mSamples.pop_front();
}
