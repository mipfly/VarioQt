#include "Distance.h"

Distance::Distance()
{

}

Distance Distance::fromKiloMeters(float distanceKiloMeters)
{
    Distance d;
    d.setValue(distanceKiloMeters*1000);
    return d;
}

Distance Distance::fromMeters(float distanceMeters)
{
    Distance d;
    d.setValue(distanceMeters);
    return d;
}

Distance Distance::fromMiles(float distanceMiles)
{
    Distance d;
    d.setValue(distanceMiles*1609.344);
    return d;
}

Distance Distance::fromFeets(float distanceFeets)
{
    Distance d;
    d.setValue(distanceFeets*0.3048);
    return d;
}

float Distance::toKiloMeters()
{
    return mValue/1000;
}

float Distance::toMeters()
{
    return mValue;
}

float Distance::toMiles()
{
    return mValue/1609.344;
}

float Distance::toFeets()
{
    return mValue/0.3048;
}
