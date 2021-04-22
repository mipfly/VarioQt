#include "Distance.h"

const double Distance::mFromKm=1000.0;     // 1000.0 meters in 1 km.
const double Distance::mFromMile=1609.344; // 1609.344 meters in a statute mile
const double Distance::mFromNMile=1852.0;  // 1852 meters in a nautical mile
const double Distance::mFromFeet=0.3048;   // a foot is a bit more than 30 cm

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

float Distance::toKiloMeters() const
{
    return mValue/1000;
}

float Distance::toMeters() const
{
    return mValue;
}

float Distance::toMiles() const
{
    return mValue/1609.344;
}

float Distance::toFeets() const
{
    return mValue/0.3048;
}
