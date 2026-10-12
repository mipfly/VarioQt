#ifndef TAKEOFFLOCATIONRESOLVER_H
#define TAKEOFFLOCATIONRESOLVER_H

#include "TakeoffCatalogue.h"
#include <QVariant>
#include <functional>

namespace TakeoffIdentification {

enum RadiusLimits { DefaultRadiusMeters = 500, MinRadiusMeters = 1, MaxRadiusMeters = 5000 };
QString radiusSettingsKey();
struct RadiusConfiguration {
    int meters = DefaultRadiusMeters;
    bool usedDefault = true;
};
// Integral QVariant types or decimal integer QString (for INI settings).
// Bool, floating-point types, conversion failure and out-of-range values default.
RadiusConfiguration validatedRadius(const QVariant &value);

struct PositionEvidence {
    Coord coordinate;
    bool coordinateAvailable = false;
    bool fixAvailable = false;
};
struct LegacyWaypointMatch {
    bool found = false;
    QString name; // Raw waypoint name, never a no-match sentinel.
    int index = -1;
    double distanceMeters = 0;
};
using LegacyLookup = std::function<LegacyWaypointMatch(const Coord &)>;

enum class MatchStatus {
    Matched, Unmatched, PositionUnavailable, PositionInvalid, CatalogueUnavailable, Uninitialized
};
enum class MatchSource { None, Dedicated, Legacy };
struct MatchResult {
    TakeoffCatalogue::Status catalogueStatus = TakeoffCatalogue::Status::Uninitialized;
    TakeoffCatalogue::Diagnostic catalogueDiagnostic;
    MatchStatus status = MatchStatus::Uninitialized;
    MatchSource source = MatchSource::None;
    // Only meaningful when status == Matched; index is catalogue/active-list index.
    QString name;
    int index = -1;
    double distanceMeters = 0;
};

// No file/settings/singleton access. Only eligible Missing may invoke legacy.
// Invalid direct radius arguments safely use 500, independently of legacy's 250.
MatchResult resolve(const TakeoffCatalogue &catalogue, const PositionEvidence &position,
                    int radiusMeters = DefaultRadiusMeters,
                    const LegacyLookup &legacy = LegacyLookup());

}
#endif
