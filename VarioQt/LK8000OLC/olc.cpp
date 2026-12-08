#include "Avionics/AircraftManager.h"
/*
VarioQt
Copyright (C) 2019  SC TechSwarm SRL

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "olc.h"
#include <QDebug>
#include <cmath>
#include <limits>


OLC::OLC(int handicap, int altLoss, QObject *parent) : QObject(parent),contest(handicap,altLoss)
{
    lastPush = QTime::currentTime();
}

void OLC::Dump(const CContestMgr::TType type) const
{
  const CContestMgr::CResult &result = contest.Result(type);
  qDebug() << "Contest '" << CContestMgr::TypeToString(type) << "':";
  qDebug() << " - Distance: " << result.Distance();
  qDebug() << " - Score: " << result.Score();
  //for(CPointGPSArray::const_iterator it=result.PointArray().begin(); it!=result.PointArray().end(); ++it)
        //qDebug() << " - " << TimeToString(it->Time());

  //_kml.Dump(result);
}

void OLC::processGpsCoord(Coord coord)
{
    if (mRouter) {
        auto &aircraft = AircraftManager::instance().aircraft;
        if (!mRouter->publicationActive() || !aircraft.legacyFlightOutputsAllowed()) return;
        // An outage adds no point; the flight collected so far is kept.
        if (!mRouter->available(FlightDataRouter::Field::Fix) || !coord.hasGpsHeight()) return;
        if (aircraft.usingTypedCompatibility()) return;
        if (mTypedInput) resetSourceState();
        pushObservation(coord, coord.gpsHeight(), mRouter->nowMs(),
            FlightDataFrame::AltitudeReference::DeviceReportedMsl);
        return;
    }
    if(abs(lastPush.secsTo(QTime::currentTime()))>5)
    {
        lastPush = QTime::currentTime();
        addKernelPoint(QTime(0,0).secsTo(coord.snaptime()), coord, coord.gpsHeight());
        Dump(CContestMgr::TYPE_FAI_3_TPS);
        //Dump(CContestMgr::TYPE_OLC_CLASSIC_PREDICTED);
    }
}

int OLC::getOptimisedDist(const CContestMgr::TType type)
{
    const CContestMgr::CResult &result = contest.Result(type);
    return result.Distance();
}

QList<Coord> OLC::getOptimisedPoints(const CContestMgr::TType type)
{
    QList<Coord> ret;
    const CContestMgr::CResult &result = contest.Result(type);
    for(CPointGPSArray::const_iterator it=result.PointArray().begin(); it!=result.PointArray().end(); ++it)
    {
        Coord point;
        point.setLat(it->Latitude());
        point.setLon(it->Longitude());
        ret.append(point);
    }
    return ret;
}

float OLC::getOptimisedScore(const CContestMgr::TType type)
{
    const CContestMgr::CResult &result = contest.Result(type);
    return result.Score();
}

void OLC::resetSourceState()
{
    mObservedMs = mAdmittedMs = mSegmentStartMs = -1;
    mTemporal = mExhausted = mTypedInput = false;
    mReference = FlightDataFrame::AltitudeReference::Unknown;
    contest.ResetSourceState();
    lastPush = QTime::currentTime(); // fresh LIVE wall admission anchor, not Replay time
    mAvailable = false;
}

bool OLC::available() const
{
    return (AircraftManager::instance().aircraft.legacyFlightOutputsAllowed()
        || (mTemporal && AircraftManager::instance().aircraft.flightProcessingAllowed()))
        && (mAvailable);
}

bool OLC::resultAvailable(CContestMgr::TType type) const
{
    return (AircraftManager::instance().aircraft.legacyFlightOutputsAllowed()
        || (mTemporal && AircraftManager::instance().aircraft.flightProcessingAllowed()))
        && (type >= CContestMgr::TYPE_OLC_CLASSIC && type < CContestMgr::TYPE_NUM && contest.Result(type).Type() == type);
}

void OLC::addKernelPoint(unsigned seconds, Coord position, short altitude)
{
    contest.Add(new CPointGPS(seconds, position.getLat().toDouble(), position.getLon().toDouble(), altitude));
    mAvailable = true;
}

void OLC::pushObservation(Coord position, double altitude, qint64 timeMs,
                          FlightDataFrame::AltitudeReference reference)
{
    using Ref = FlightDataFrame::AltitudeReference;
    if (!position.isValid() || !std::isfinite(altitude) || altitude < std::numeric_limits<short>::min()
            || altitude > std::numeric_limits<short>::max() || timeMs < 0
            || (reference != Ref::DeviceReportedMsl && reference != Ref::GnssEllipsoid)) {
        resetSourceState(); return;
    }
    // Only typed history is cut at a gap; a LIVE flight continues across it.
    if (mObservedMs >= 0 && (timeMs < mObservedMs || (mTypedInput && timeMs - mObservedMs > 5000)
            || reference != mReference)) resetSourceState();
    if (timeMs == mObservedMs) return;
    mTemporal = true; mReference = reference;
    mObservedMs = timeMs;
    if (mSegmentStartMs < 0) mSegmentStartMs = mAdmittedMs = timeMs;
    // CPointGPS's existing wrap comparison supports a single <=16h segment.
    // Do not reinterpret a longer recording as a new flight or alter scoring.
    if (timeMs - mSegmentStartMs > qint64(16)*3600000) {
        contest.ResetSourceState(); mAvailable = false; mExhausted = true;
    }
    if (mExhausted || (timeMs - mAdmittedMs)/1000 <= 5) return;
    mAdmittedMs = timeMs;
    addKernelPoint(unsigned((timeMs/1000)%CPointGPS::DAY_SECONDS), position, short(altitude));
}

bool OLC::bindFlightProcessing(FlightDataRouter &router)
{
    using R = FlightDataRouter;
    using F = FlightDataFrame;
    auto &aircraft = AircraftManager::instance().aircraft;
    if (!router.onOwnerThread() || thread() != router.thread() || aircraft.flightDataRouter() != &router) return false;
    if (mRouter == &router) return true;
    for (const auto &connection : mConnections) disconnect(connection);
    mConnections.clear(); resetSourceState(); mCommit = 0; mRouter = &router;
    mConnections << connect(&router, &R::fixCoordonateReceived, this, &OLC::processGpsCoord, Qt::DirectConnection);
    mConnections << connect(&aircraft, &Aircraft::primaryCompatibilityCommitted, this,
        [this, &aircraft](quint64 commit) {
            if (!mRouter || !aircraft.flightProcessingAllowed()) return;
            const auto state = aircraft.primaryCompatibilityState();
            if (state.lastCommit.commitId != commit || commit <= mCommit) return;
            mCommit = commit;
            if (state.lastCommit.source.origin == FlightSourceOrigin::Demo) { resetSourceState(); return; }
            if (!mTypedInput) resetSourceState();
            const auto &clock = state.lastCommit.time;
            const qint64 time = state.lastCommit.source.origin == FlightSourceOrigin::Live
                ? (clock.hasMeasurementTime ? clock.measurementTimeMs : -1)
                : (clock.hasSourceElapsedTime ? clock.sourceElapsedTimeMs : -1);
            const auto continuity = state.lastCommit.continuity;
            if (continuity == F::Continuity::Break || continuity == F::Continuity::NoPredecessor
                    || time < 0 || (mObservedMs >= 0 && (time < mObservedMs || time - mObservedMs > 5000)))
                resetSourceState();
            mTypedInput = true;
            if (!aircraft.available(R::Field::Fix) || !aircraft.available(R::Field::Coordinate)
                    || !aircraft.available(R::Field::GpsAltitude)) { resetSourceState(); return; }
            const auto *currentAltitude = state.gpsAltitude.data.value();
            if (mObservedMs >= 0 && currentAltitude && currentAltitude->reference != mReference) {
                resetSourceState(); mTypedInput = true;
            }
            if (!aircraft.primaryObservationChanged(R::Field::Coordinate)) return;
            // Position and altitude must describe the SAME observation. Carried
            // altitude is not a recorded height for a newly supplied position.
            if (state.gpsAltitude.stamp.commitId != commit || time < 0) { resetSourceState(); return; }
            const auto *altitude = state.gpsAltitude.data.value();
            if (!altitude) { resetSourceState(); return; }
            pushObservation(aircraft.coord(), altitude->meters, time, altitude->reference);
        }, Qt::DirectConnection);
    mConnections << connect(&router, &R::sourceFieldUnavailable, this, [this](int field) {
        if (field == int(R::Field::Fix) || field == int(R::Field::Coordinate) || field == int(R::Field::GpsAltitude)) {
            if (mTypedInput || !mRouter || mRouter->transitionToken().origin != FlightSourceOrigin::Live)
                resetSourceState();
        }
    }, Qt::DirectConnection);
    mConnections << connect(&router, &R::sourceResetRequired, this, [this](quint64) { resetSourceState(); }, Qt::DirectConnection);
    mConnections << connect(&router, &QObject::destroyed, this, [this] { resetSourceState(); }, Qt::DirectConnection);
    return true;
}
