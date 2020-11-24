#ifndef SPEED_H
#define SPEED_H

#include "BaseUnit.h"

class Speed : public BaseUnit
{
public:
    Speed();
    static Speed fromKnots(float speedKnots);

    float toKilometersPerHour();
};

#endif // SPEED_H
