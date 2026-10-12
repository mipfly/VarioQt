#include "ThermalMap.h"

#include "Avionics/AircraftManager.h"

ThermalMap::ThermalMap(QObject *parent) : QObject(parent)
{
    mClock.start();

    // Each GPS fix contributes its position and the vario reading at that moment.
    connect(&AircraftManager::instance().aircraft, &Aircraft::coordChanged,
            this, &ThermalMap::onCoord);

    mFlushTimer.setInterval(IntervalMs);
    connect(&mFlushTimer, &QTimer::timeout, this, &ThermalMap::flush);
    mFlushTimer.start();
}

void ThermalMap::onCoord(Coord coord)
{
    const Aircraft &aircraft = AircraftManager::instance().aircraft;
    if (aircraft.sourceStateWasReset() && !aircraft.available(FlightDataRouter::Field::VerticalSpeed)) return;
    if (!coord.isValid())
        return;

    const float  climb = AircraftManager::instance().aircraft.verticalSpeed().value();
    const qint64 now   = mClock.elapsed();

    // 5-second cell accumulation (the 15-min memory).
    mSumLat   += coord.getLat().toDouble();
    mSumLon   += coord.getLon().toDouble();
    mSumClimb += climb;
    mCount++;

    // Raw short-window buffer, un-merged (the centering band).
    RawSample s;
    s.coord = coord;
    s.climb = climb;
    s.tMs   = now;
    mRaw.append(s);
    while (!mRaw.isEmpty() && mRaw.first().tMs < now - RawWindowMs)
        mRaw.removeFirst();
}

void ThermalMap::flush()
{
    // Emit one cell for the interval just elapsed (skip if we had no fix).
    if (mCount > 0) {
        ThermalCell cell;
        cell.coord.setLat(mSumLat / mCount);
        cell.coord.setLon(mSumLon / mCount);
        cell.climb = (float)(mSumClimb / mCount);
        cell.tMs   = mClock.elapsed();
        mCells.append(cell);

        mSumLat = mSumLon = mSumClimb = 0.0;
        mCount = 0;
    }

    // Drop anything past the rolling window.
    const qint64 cutoff = mClock.elapsed() - WindowMs;
    while (!mCells.isEmpty() && mCells.first().tMs < cutoff)
        mCells.removeFirst();
}

void ThermalMap::resetSourceState()
{
    mCells.clear(); mRaw.clear();
    mSumLat = mSumLon = mSumClimb = 0; mCount = 0;
    mClock.restart(); // source-time conversion is a later phase
}
