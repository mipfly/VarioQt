#include "FlightTrail.h"

const QList<FlightTrailPoint> &FlightTrail::trail() const
{
    return mTrail;
}

FlightTrail::FlightTrail(int length)
{
    mLength = length;
}

void FlightTrail::pushPossition(Coord pos)
{
    if(mVerticalSpeedSet && mHeightSet)
    {
        mTrail.append(FlightTrailPoint(pos,mVerticalSpeed,mHeight));
        if(mTrail.count()>mLength)mTrail.removeFirst();
    }
}

void FlightTrail::pushHeight(Height height)
{
    mHeight = height;
    mHeightSet = true;
}

void FlightTrail::pushVerticalSpeed(Speed speed)
{
    mVerticalSpeed = speed;
    mVerticalSpeedSet = true;
}

FlightTrailPoint::FlightTrailPoint(Coord c, Speed vs, Height h)
{
    possition = c;
    verticalSpeed = vs;
    height = h;
}

void FlightTrail::resetSourceState()
{
    mTrail.clear(); mHeight = Height(); mVerticalSpeed = Speed();
    mHeightSet = mVerticalSpeedSet = false;
}
