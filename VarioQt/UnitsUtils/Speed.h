#ifndef SPEED_H
#define SPEED_H

#include "BaseUnit.h"

class Speed : public BaseUnit
{
public:
    Speed(const float &value = 0);
    Speed(const BaseUnit &b) : BaseUnit(b){}
    static Speed fromKnots(float speedKnots);
    static Speed fromKilometersPerHour(float speedKilometersPerHour);

    float toKilometersPerHour();
    float toKnots();
    float toMilesPerHour();
    float toFeetsPerMinute();
};

#endif // SPEED_H
