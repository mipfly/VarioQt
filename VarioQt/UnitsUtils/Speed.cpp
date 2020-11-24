#include "Speed.h"

Speed::Speed()
{

}

Speed Speed::fromKnots(float speedKnots)
{
    Speed s;
    s.setValue(speedKnots * 0.51444444444);
    return s;
}

float Speed::toKilometersPerHour()
{
    return mValue * 3.6;
}
