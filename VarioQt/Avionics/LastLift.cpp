#include "Avionics/AircraftManager.h"
#include "LastLift.h"
#include <algorithm>
#include <QPointer>
#include <cmath>

LastLift::LastLift(double dacayCmps, double minCmps, QObject *parent) : QObject(parent)
{
    mDecayCmps = dacayCmps; mMinCmps = minCmps;
    mClock.start();
}

Coord LastLift::coordonate() { return mLastLiftCoordonates; }
double LastLift::averageLift() { return mLastLiftAverageCmps; }

void LastLift::pushCoord(Coord location) { pushCoordAt(location, mClock.elapsed()); }
void LastLift::pushVerticalSpeed(Speed speed) { pushVerticalSpeedAt(speed, mClock.elapsed()); }

bool LastLift::averageAt(qint64 timestampMs, double &cmps) const
{
    double sum = 0; qint64 covered = 0;
    for (const auto &sample : mSamples) {
        const qint64 duration = std::max(qint64(0), std::min(timestampMs, sample.endMs)
            - std::max(timestampMs - AverageWindowMs, sample.startMs));
        covered += duration; sum += sample.cmps * duration;
    }
    if (covered != AverageWindowMs) return false; // no extrapolation into missing time
    cmps = sum / covered;
    return true;
}

void LastLift::pushVerticalSpeedAt(Speed speed, qint64 timestampMs, qint64 intervalStartMs)
{
    if (timestampMs < 0 || !std::isfinite(speed.value())) return;
    if (mLastVarioMs >= 0 && (timestampMs < mLastVarioMs || timestampMs - mLastVarioMs > 5000))
        resetSourceState();
    if (intervalStartMs >= 0 && (intervalStartMs >= timestampMs || timestampMs - intervalStartMs > 5000)) return;
    if (timestampMs == mLastVarioMs) return; // a new zero-duration value adds no history
    if (intervalStartMs >= 0 && mLastVarioMs >= 0 && intervalStartMs != mLastVarioMs)
        resetSourceState(); // missing or overlapping support cannot be joined
    const qint64 start = intervalStartMs >= 0 ? intervalStartMs : mLastVarioMs;
    if (start >= 0 && timestampMs > start)
        mSamples.append(Sample{start, timestampMs, speed.value() * 100.0});
    mLastVarioMs = timestampMs;
    while (!mSamples.empty() && mSamples.first().endMs <= timestampMs - AverageWindowMs)
        mSamples.removeFirst();
}

void LastLift::pushCoordAt(Coord location, qint64 timestampMs)
{
    if (!location.isValid() || timestampMs < 0 || timestampMs <= mLastCoordMs) return;
    const qint64 duration = mLastCoordMs < 0 ? 0 : timestampMs - mLastCoordMs;
    mLastCoordMs = timestampMs;
    if (mLastDecayed > 0) mLastDecayed -= mDecayCmps * duration / 1000.0;
    double average = 0;
    if (mLastVarioMs >= 0 && timestampMs >= mLastVarioMs && timestampMs - mLastVarioMs <= 5000
            && averageAt(mLastVarioMs, average) && average > mLastDecayed && average > mMinCmps) {
        mLastLiftCoordonates = location;
        mLastLiftAverageCmps = mLastDecayed = average;
        mAvailable = true;
    }
    if (!available()) return;
    const QPointer<LastLift> alive(this);
    emit liftDir(Angle::fromRadians(location.bearingTo(mLastLiftCoordonates)));
    if (!alive || !available()) return;
    emit liftDist(location.distanceSphere(mLastLiftCoordonates));
}

void LastLift::resetSourceState()
{
    mLastLiftCoordonates = Coord(); mLastPushedCoordonate = Coord();
    mLastLiftAverageCmps = mLastDecayed = 0; mAvailable = false;
    mSamples.clear(); mLastVarioMs = mLastCoordMs = -1;
    mClock.restart();
}

bool LastLift::available() const
{
    return AircraftManager::instance().aircraft.flightProcessingAllowed() && mAvailable;
}
