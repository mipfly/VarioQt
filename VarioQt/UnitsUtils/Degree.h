#ifndef DEGREE_H
#define DEGREE_H

#include "BaseUnit.h"

class Angle : public BaseUnit
{
public:
    Angle();
    Angle(const BaseUnit &b) : BaseUnit(b){}

    static Angle fromRadians(float rad);
    static Angle fromDegrees(float degrees);

    float toDegrees();
    float toRadians();
};

#endif // DEGREE_H
