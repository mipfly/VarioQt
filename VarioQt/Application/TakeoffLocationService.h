#ifndef TAKEOFFLOCATIONSERVICE_H
#define TAKEOFFLOCATIONSERVICE_H

#include "NavigationWaypoint/TakeoffLocationResolver.h"

// Application-thread owner. Construction/instance()/resolve perform no I/O.
// The first explicit initialization freezes even Missing/Invalid/Empty states.
class TakeoffLocationService
{
public:
    TakeoffLocationService() = default;
    TakeoffLocationService(const TakeoffLocationService &) = delete;
    TakeoffLocationService &operator=(const TakeoffLocationService &) = delete;
    static TakeoffLocationService &instance();
    bool initializeOnce(const QString &path, const QVariant &radius = QVariant());
    bool initialized() const { return mInitialized; }
    const TakeoffCatalogue &catalogue() const { return mCatalogue; }
    const TakeoffIdentification::RadiusConfiguration &radiusConfiguration() const { return mRadius; }
    TakeoffIdentification::MatchResult resolve(
        const TakeoffIdentification::PositionEvidence &position,
        const TakeoffIdentification::LegacyLookup &legacy = TakeoffIdentification::LegacyLookup()) const;
private:
    bool mInitialized = false;
    TakeoffCatalogue mCatalogue;
    TakeoffIdentification::RadiusConfiguration mRadius;
};

#endif
