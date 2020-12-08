#include "LastLift.h"

#include "VarioAverageManager.h"

LastLift::LastLift(double dacayCmps, double minCmps, QObject *parent)
{
    Q_UNUSED ( parent )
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
    double averageLift = VarioAverageManager::instance().average().value()*100;

    if(averageLift > mLastDecayed && averageLift > mMinCmps)
    {
        //save the new termal
        mLastLiftCoordonates = location;
        mLastLiftAverageCmps = mLastDecayed = averageLift;
    }

    emit liftDir(Degree::fromRadians(location.bearingTo(mLastLiftCoordonates)));
    emit liftDist(location.distanceSphere(mLastLiftCoordonates));
}
