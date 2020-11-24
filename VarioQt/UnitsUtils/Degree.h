#ifndef DEGREE_H
#define DEGREE_H

#include "BaseUnit.h"

class Degree : BaseUnit
{
public:
    Degree();

    static Degree fromRadians(float rad);
    static Degree fromDegrees(float degrees);

    float toDegrees();
    float toRadians();
};

#endif // DEGREE_H
