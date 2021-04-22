#ifndef DISTANCE_H
#define DISTANCE_H

#include "BaseUnit.h"

class Distance : public BaseUnit
{
public:
    Distance();
    Distance(const BaseUnit& b) : BaseUnit(b){}

    static Distance fromKiloMeters(float distanceKiloMeters);
    static Distance fromMeters(float distanceMeters);
    static Distance fromMiles(float distanceMiles);
    static Distance fromFeets(float distanceFeets);

    static const double mFromKm;
    static const double mFromMile;
    static const double mFromNMile;
    static const double mFromFeet;

    float toKiloMeters() const;
    float toMeters() const;
    float toMiles() const;
    float toFeets() const;
};

#endif // DISTANCE_H
