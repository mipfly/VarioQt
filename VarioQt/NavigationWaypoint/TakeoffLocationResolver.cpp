#include "TakeoffLocationResolver.h"
#include <cmath>

namespace TakeoffIdentification {

QString radiusSettingsKey()
{
    return QStringLiteral("TakeoffIdentification/maxDistanceMeters");
}

RadiusConfiguration validatedRadius(const QVariant &value)
{
    RadiusConfiguration result;
    bool ok = false;
    qlonglong meters = 0;
    switch (value.type()) {
    case QVariant::Int:
    case QVariant::UInt:
    case QVariant::LongLong:
        meters = value.toLongLong(&ok);
        break;
    case QVariant::ULongLong: {
        const qulonglong unsignedMeters = value.toULongLong(&ok);
        if (ok && unsignedMeters <= MaxRadiusMeters) meters = qlonglong(unsignedMeters);
        else ok = false;
        break;
    }
    case QVariant::String: {
        const QString token = value.toString().trimmed();
        int i = 0;
        if (!token.isEmpty() && (token.at(0) == '+' || token.at(0) == '-')) ++i;
        const int start = i;
        while (i < token.size() && token.at(i) >= '0' && token.at(i) <= '9') ++i;
        if (i == start || i != token.size()) break;
        meters = token.toLongLong(&ok, 10);
        break;
    }
    default: break;
    }
    if (ok && meters >= MinRadiusMeters && meters <= MaxRadiusMeters) {
        result.meters = int(meters);
        result.usedDefault = false;
    }
    return result;
}

MatchResult resolve(const TakeoffCatalogue &catalogue, const PositionEvidence &position,
                    int radiusMeters, const LegacyLookup &legacy)
{
    MatchResult result;
    result.catalogueStatus = catalogue.status();
    result.catalogueDiagnostic = catalogue.diagnostic();
    if (!position.coordinateAvailable || !position.fixAvailable || !position.coordinate.isValid()) {
        result.status = MatchStatus::PositionUnavailable;
        return result;
    }
    const double latitude = position.coordinate.getLat().toDouble();
    const double longitude = position.coordinate.getLon().toDouble();
    if (!std::isfinite(latitude) || !std::isfinite(longitude) ||
        latitude < -90 || latitude > 90 || longitude < -180 || longitude > 180) {
        result.status = MatchStatus::PositionInvalid;
        return result;
    }
    if (catalogue.status() == TakeoffCatalogue::Status::Uninitialized) return result;
    result.status = MatchStatus::Unmatched;
    if (catalogue.status() == TakeoffCatalogue::Status::Missing) {
        if (!legacy) return result;
        const LegacyWaypointMatch candidate = legacy(position.coordinate);
        if (candidate.found && candidate.index >= 0 && !candidate.name.isEmpty() &&
            std::isfinite(candidate.distanceMeters) && candidate.distanceMeters >= 0 &&
            candidate.distanceMeters < 250) {
            result.status = MatchStatus::Matched;
            result.source = MatchSource::Legacy;
            result.name = candidate.name;
            result.index = candidate.index;
            result.distanceMeters = candidate.distanceMeters;
        }
        return result;
    }
    if (catalogue.status() != TakeoffCatalogue::Status::Usable) {
        result.status = MatchStatus::CatalogueUnavailable;
        return result;
    }
    if (radiusMeters < MinRadiusMeters || radiusMeters > MaxRadiusMeters)
        radiusMeters = DefaultRadiusMeters;
    const QVector<TakeoffCatalogue::Entry> &entries = catalogue.entries();
    for (int i = 0; i < entries.size(); ++i) {
        const auto &entry = entries.at(i);
        const double distance = position.coordinate.distanceSphere(entry.coordinate).toMeters();
        if (!std::isfinite(distance) || distance < 0 || distance > radiusMeters) continue;
        if (result.status == MatchStatus::Matched && distance >= result.distanceMeters) continue;
        result.status = MatchStatus::Matched;
        result.source = MatchSource::Dedicated;
        result.name = entry.name;
        result.index = i;
        result.distanceMeters = distance;
    }
    return result;
}

}
