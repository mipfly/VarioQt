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
    FlightDataRouter &router = FlightDataRouter::instance();
    connect(&router, &FlightDataRouter::speedSamplePending, this, &GroundSpeedAverage::onSpeed, Qt::DirectConnection);
    connect(&router, &FlightDataRouter::fixSignalGood, this, &GroundSpeedAverage::onFixStatus, Qt::DirectConnection);
    router.registerResetParticipant("ground-speed-average", this, [this, &router](FlightDataRouter::Token token) {
        reset(); router.acknowledgeReset("ground-speed-average", token);
    });
}

GroundSpeedAverage::Result GroundSpeedAverage::average(qint64 windowMs)
{
    return average(windowMs, FlightDataRouter::instance().nowMs());
}

void GroundSpeedAverage::onSpeed(qint64 timestampMs, Speed speed)
{
    mPendingSpeed = speed;
    mPendingTimestampMs = timestampMs;
    mHasPendingSpeed = true;
}

void GroundSpeedAverage::onFixStatus(bool valid)
{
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
    if (!mSamples.empty()) {
        const qint64 previousMs = mSamples.back().timestampMs;
        if (timestampMs < previousMs || timestampMs - previousMs > MaxSampleGapMs)
            reset();
    }
    if (!mSamples.empty() && timestampMs == mSamples.back().timestampMs)
        mSamples.back().metersPerSecond = value;
    else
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
    if (mSamples.empty() || nowMs < mSamples.back().timestampMs
            || nowMs - mSamples.back().timestampMs > MaxSampleGapMs)
        return result;

    const qint64 startMs = std::max(nowMs - windowMs, mSamples.front().timestampMs);
    const qint64 durationMs = nowMs - startMs;
    result.valid = true;
    if (durationMs == 0) {
        result.metersPerSecond = mSamples.back().metersPerSecond;
        return result;
    }

    double integral = 0.0;
    for (std::size_t i = 0; i < mSamples.size(); ++i) {
        const qint64 beginMs = std::max(startMs, mSamples[i].timestampMs);
        const qint64 endMs = i + 1 < mSamples.size()
                ? mSamples[i + 1].timestampMs : nowMs;
        if (endMs > beginMs)
            integral += mSamples[i].metersPerSecond * double(endMs - beginMs);
    }
    result.metersPerSecond = integral / double(durationMs);
    return result;
}
