#include "Degree.h"

Degree::Degree()
{

}

Degree Degree::fromRadians(float rad)
{
    Degree d;
    d.setValue(rad);
    return d;
}

Degree Degree::fromDegrees(float degrees)
{
    Degree d;
    d.setValue(degrees * 0.0174532925);
    return d;
}

float Degree::toDegrees()
{
    return mValue / 0.0174532925;
}

float Degree::toRadians()
{
    return mValue;
}
