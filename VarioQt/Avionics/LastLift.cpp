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
    }

    emit liftDir(Angle::fromRadians(location.bearingTo(mLastLiftCoordonates)));
    emit liftDist(location.distanceSphere(mLastLiftCoordonates));
}

void LastLift::pushVerticalSpeed(Speed speed)
{
    mVarioAverage.pushValue(speed);
}
