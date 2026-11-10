#include "ThermalMap.h"
#include "Avionics/AircraftManager.h"
#include <cmath>

ThermalMap::ThermalMap(QObject *parent) : QObject(parent) { mClock.start(); }

void ThermalMap::onCoord(Coord coord)
{
    const Aircraft &aircraft = AircraftManager::instance().aircraft;
    if (aircraft.sourceStateWasReset() && !aircraft.available(FlightDataRouter::Field::VerticalSpeed)) return;
    pushObservation(coord, aircraft.verticalSpeed(), mClock.elapsed());
}

void ThermalMap::advanceTo(qint64 timestampMs)
{
    if (timestampMs < 0 || timestampMs < mNowMs) return;
    mNowMs = timestampMs;
    if (mCount > 0 && timestampMs - mBucketStartMs >= IntervalMs) {
        ThermalCell cell;
        cell.coord.setLat(mSumLat / mCount); cell.coord.setLon(mSumLon / mCount);
        cell.climb = mSumClimb / mCount; cell.tMs = mLastSampleMs;
        mCells.append(cell);
        mSumLat = mSumLon = mSumClimb = 0; mCount = 0;
    }
    while (!mCells.empty() && mCells.first().tMs < timestampMs - WindowMs) mCells.removeFirst();
    while (!mRaw.empty() && mRaw.first().tMs < timestampMs - RawWindowMs) mRaw.removeFirst();
}

void ThermalMap::pushObservation(Coord coord, Speed vario, qint64 timestampMs)
{
    if (!coord.isValid() || !std::isfinite(vario.value()) || timestampMs < 0
            || timestampMs < mNowMs || timestampMs <= mLastSampleMs) return;
    advanceTo(timestampMs);
    if (!mCount) mBucketStartMs = timestampMs - timestampMs % IntervalMs;
    mSumLat += coord.getLat().toDouble(); mSumLon += coord.getLon().toDouble();
    mSumClimb += vario.value(); ++mCount;
    mLastSampleMs = timestampMs;
    mRaw.append(RawSample{coord, vario.value(), timestampMs});
}

void ThermalMap::flush()
{
    // UI/event-loop activity cannot move the selected source clock.
    advanceTo(elapsedMs());
}

void ThermalMap::resetSourceState()
{
    mCells.clear(); mRaw.clear();
    mSumLat = mSumLon = mSumClimb = 0; mCount = 0;
    mNowMs = mBucketStartMs = mLastSampleMs = -1;
    mClock.restart();
}
