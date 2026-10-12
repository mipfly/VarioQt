#include "Avionics/AircraftManager.h"
#include "LastLift.h"

LastLift::LastLift(double dacayCmps, double minCmps, QObject *parent)
{
    Q_UNUSED ( parent )
    mVarioAverage.setAverageSeconds(3);
    mDecayCmps = dacayCmps;
    mMinCmps = minCmps;
    mTime.start();
}

Coord LastLift::coordonate()
{
    return mLastLiftCoordonates;
}

double LastLift::averageLift()
{
    return mLastLiftAverageCmps;
}

void LastLift::pushCoord(Coord location)
{
    //compute last termal relevance
    double dx = mTime.elapsed();
    mTime.restart();
    if(mLastDecayed > 0)
    {
        dx/=1000;
        mLastDecayed -= mDecayCmps * dx;
        //        qDebug()<<_lastDecayed;
    }
    //get actual average lift
    double averageLift = mVarioAverage.getAverageSpeed().value()*100;

    if(averageLift > mLastDecayed && averageLift > mMinCmps)
    {
        //save the new termal
        mLastLiftCoordonates = location;
        mLastLiftAverageCmps = mLastDecayed = averageLift;
        mAvailable = location.isValid() && mVarioAverage.isDataValid();
    }

    if (!mAvailable) return;
    emit liftDir(Angle::fromRadians(location.bearingTo(mLastLiftCoordonates)));
    emit liftDist(location.distanceSphere(mLastLiftCoordonates));
}

void LastLift::pushVerticalSpeed(Speed speed)
{
    mVarioAverage.pushValue(speed);
}

void LastLift::resetSourceState()
{
    mLastLiftCoordonates = Coord(); mLastPushedCoordonate = Coord();
    mLastLiftAverageCmps = mLastDecayed = 0; mAvailable = false;
    mVarioAverage.resetSourceState();
    mTime.restart(); // retain LIVE wall-time semantics; selected time is deferred
}

bool LastLift::available() const
{
    return AircraftManager::instance().aircraft.legacyFlightOutputsAllowed()
        && (mAvailable);
}
