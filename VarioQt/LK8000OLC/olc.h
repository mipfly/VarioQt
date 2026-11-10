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

#ifndef OLC_H
#define OLC_H

#include <QObject>
#include "ContestMgr.h"
#include "NavigationUtils/Coord.h"
#include <QTime>
#include "Avionics/FlightDataRouter.h"
#include "PointGPS.h"
#include <QList>

class OLC : public QObject
{
    Q_OBJECT
public:
    explicit OLC(int handicap, int altLoss, QObject *parent = nullptr);

    bool bindFlightProcessing(FlightDataRouter &router);
    void resetSourceState();
    bool available() const;
    bool resultAvailable(CContestMgr::TType type) const;
    int getOptimisedDist(const CContestMgr::TType type);
    QList<Coord> getOptimisedPoints(const CContestMgr::TType type);
    float getOptimisedScore(const CContestMgr::TType type);
signals:

public slots:
    void processGpsCoord(Coord coord);

private:
    void pushObservation(Coord position, double altitude, qint64 timeMs,
                         FlightDataFrame::AltitudeReference reference);
    void addKernelPoint(unsigned seconds, Coord position, short altitude);
    QPointer<FlightDataRouter> mRouter;
    QList<QMetaObject::Connection> mConnections;
    quint64 mCommit = 0;
    qint64 mObservedMs = -1, mAdmittedMs = -1, mSegmentStartMs = -1;
    FlightDataFrame::AltitudeReference mReference = FlightDataFrame::AltitudeReference::Unknown;
    bool mTemporal = false, mExhausted = false, mTypedInput = false;
    CContestMgr contest;
    QTime lastPush;
    bool mAvailable = false;
    void Dump(const CContestMgr::TType type) const;
};

#endif // OLC_H
