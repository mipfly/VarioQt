#include "TakeoffLocationService.h"

TakeoffLocationService &TakeoffLocationService::instance()
{
    static TakeoffLocationService service;
    return service;
}

bool TakeoffLocationService::initializeOnce(const QString &path, const QVariant &radius)
{
    if (mInitialized) return false;
    mRadius = TakeoffIdentification::validatedRadius(radius);
    mCatalogue = TakeoffCatalogue::loadFile(path);
    mInitialized = true;
    return true;
}

TakeoffIdentification::MatchResult TakeoffLocationService::resolve(
    const TakeoffIdentification::PositionEvidence &position,
    const TakeoffIdentification::LegacyLookup &legacy) const
{
    return TakeoffIdentification::resolve(mCatalogue, position, mRadius.meters, legacy);
}
