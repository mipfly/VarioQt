#include "Degree.h"

Angle::Angle()
{

}

Angle Angle::fromRadians(float rad)
{
    Angle d;
    d.setValue(rad);
    return d;
}

Angle Angle::fromDegrees(float degrees)
{
    Angle d;
    d.setValue(degrees * 0.0174532925);
    return d;
}

float Angle::toDegrees()
{
    return mValue / 0.0174532925;
}

float Angle::toRadians()
{
    return mValue;
}
