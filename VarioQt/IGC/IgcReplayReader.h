#ifndef IGCREPLAYREADER_H
#define IGCREPLAYREADER_H

#include <QDate>
#include <QVector>
#include <functional>
class QFile;
#include "IgcReplaySample.h"

struct IgcReplayExtensionDefinition
{
    int firstColumn; // IGC one-based, inclusive
    int lastColumn;
    QString code;
};

class IgcReplayReader
{
public:
    // Additive metadata only: raw sample availability and derivative behavior
    // remain unchanged. Consumers decide whether a numeric channel is usable.
    enum class AltitudeAvailability { Unspecified, Recorded, Absent, Invalid };
    enum class AltitudeDatum { Unknown, Wgs84Ellipsoid, Geoid, StandardPressure, MeanSeaLevel };
    struct AltitudeMetadata {
        AltitudeAvailability availability = AltitudeAvailability::Unspecified;
        AltitudeDatum datum = AltitudeDatum::Unknown;
        QString declaration;
    };
    struct Limits {
        // About 11.5 days at 1 Hz; not a product flight-duration limit.
        qint64 maxInputBytes;
        int maxRawRecords;
        int maxLineBytes;
        int maxExtensions;
        Limits() : maxInputBytes(128 * 1024 * 1024), maxRawRecords(1000000),
                   maxLineBytes(4096), maxExtensions(64) {}
    };
    struct Result {
        bool ok = false;
        QString error; // fail-fast, line-numbered; no partial samples on failure
        QVector<IgcReplaySample> samples;
        QVector<IgcReplayExtensionDefinition> extensionDefinitions;
        QDate date; // invalid explicitly means unavailable
        AltitudeMetadata gpsAltitudeMetadata;
        AltitudeMetadata pressureAltitudeMetadata;
        int rawBRecords = 0;
        int duplicateTimestamps = 0;
        int coalescedValidRecords = 0;
        int invalidFixRecords = 0; // raw V records, not malformed records
        qint64 maximumPositiveGapMs = 0;
    };
    // Caller owns an already-open descriptor at offset zero; never reopen by path.
    // Cancellation is checked between bounded physical-line reads.
    static Result readOpenFile(QFile &file, const Limits &limits,
                               const std::function<bool()> &canceled = {});
    static Result readFile(const QString &path, const Limits &limits = Limits());
};

#endif
