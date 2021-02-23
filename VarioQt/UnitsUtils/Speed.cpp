#include "Speed.h"
#include "UnitConverter.h"

Speed::Speed(const float &value) : BaseUnit(value)
{

}

Speed Speed::fromKnots(float speedKnots)
{
    Speed s;
    s.setValue(speedKnots * 0.51444444444);
    return s;
}

Speed Speed::fromKilometersPerHour(float speedKilometersPerHour)
{
    Speed s;
    s.setValue(speedKilometersPerHour * 0.2777778);
    return s;
}

float Speed::toKilometersPerHour()
{
    return UnitConverter::metersPerSecondToKilometersPerHour(mValue);
}

float Speed::toKnots()
{
    return UnitConverter::metersPerSecondToKnots(mValue);
}

float Speed::toMilesPerHour()
{
    return UnitConverter::metersPerSecondToMilesPerHour(mValue);
}

float Speed::toFeetsPerMinute()
{
    return UnitConverter::metersPerSecondToFeetsPerMinute(mValue);
}
