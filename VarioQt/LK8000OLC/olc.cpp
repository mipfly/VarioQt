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
    if(abs(lastPush.secsTo(QTime::currentTime()))>5)
    {
        lastPush = QTime::currentTime();
        contest.Add(new CPointGPS(QTime(0,0).secsTo(coord.snaptime()),coord.getLat().toDouble(),coord.getLon().toDouble(),coord.gpsHeight()));
        mAvailable = true;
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
    contest.ResetSourceState();
    lastPush = QTime::currentTime(); // fresh LIVE wall admission anchor, not Replay time
    mAvailable = false;
}

bool OLC::available() const
{
    return AircraftManager::instance().aircraft.legacyFlightOutputsAllowed()
        && (mAvailable);
}

bool OLC::resultAvailable(CContestMgr::TType type) const
{
    return AircraftManager::instance().aircraft.legacyFlightOutputsAllowed()
        && (type >= CContestMgr::TYPE_OLC_CLASSIC && type < CContestMgr::TYPE_NUM && contest.Result(type).Type() == type);
}
