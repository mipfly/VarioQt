#include "IgcReplayReader.h"
#include <QFile>
#include <QSet>
#include <QTime>
#include <algorithm>
#include <limits>

namespace {
bool decimal(const QByteArray &text, int &value)
{
    if (text.isEmpty()) return false;
    value = 0;
    for (char c : text) {
        if (c < '0' || c > '9') return false;
        if (value > (std::numeric_limits<int>::max() - (c - '0')) / 10) return false;
        value = value * 10 + (c - '0');
    }
    return true;
}

bool altitude(const QByteArray &text, bool &available, Height &height)
{
    // Five blanks explicitly represent absence in this reader contract.
    // Numeric 00000 is present in the raw field contract. Header semantics
    // (e.g. NIL) are separate metadata for offline consumers.
    available = text != QByteArray(5, ' ');
    if (!available) return true;
    int meters = 0;
    const bool negative = text.startsWith('-');
    const bool signedField = negative || text.startsWith('+');
    if (!decimal(signedField ? text.mid(1) : text, meters)) return false;
    height = Height(Distance::fromMeters(negative ? -meters : meters));
    return true;
}

void altitudeMetadata(const QByteArray &line, bool gps, bool late,
                      IgcReplayReader::AltitudeMetadata &metadata)
{
    using Availability = IgcReplayReader::AltitudeAvailability;
    using Datum = IgcReplayReader::AltitudeDatum;
    const int colon = line.indexOf(':');
    const QByteArray code = colon >= 0 ? line.mid(colon + 1).trimmed() : QByteArray();
    Availability availability = Availability::Invalid;
    Datum datum = Datum::Unknown;
    if (code == "NIL") availability = Availability::Absent;
    else if (code == "NKN") availability = Availability::Recorded;
    else if (gps && (code == "ELL" || code == "GEO")) {
        availability = Availability::Recorded;
        datum = code == "ELL" ? Datum::Wgs84Ellipsoid : Datum::Geoid;
    } else if (!gps && (code == "ISA" || code == "MSL")) {
        availability = Availability::Recorded;
        datum = code == "ISA" ? Datum::StandardPressure : Datum::MeanSeaLevel;
    }
    // Conflicting, malformed or late declarations invalidate this channel, but
    // do not change the reader's existing acceptance of unrelated H records.
    if (late || metadata.availability == Availability::Invalid
            || (metadata.availability != Availability::Unspecified
                && (metadata.availability != availability || metadata.datum != datum)))
        availability = Availability::Invalid;
    metadata.availability = availability;
    metadata.datum = availability == Availability::Invalid ? Datum::Unknown : datum;
    metadata.declaration = QString::fromLatin1(code);
}

bool coordinate(const QByteArray &text, int degreeDigits, int maxDegrees,
                char positive, char negative, double &degrees)
{
    int whole = 0, minutes = 0, thousandths = 0;
    if (!decimal(text.left(degreeDigits), whole)
            || !decimal(text.mid(degreeDigits, 2), minutes)
            || !decimal(text.mid(degreeDigits + 2, 3), thousandths)) return false;
    const char hemisphere = text.at(degreeDigits + 5);
    if (hemisphere != positive && hemisphere != negative) return false;
    if (minutes >= 60 || whole > maxDegrees
            || (whole == maxDegrees && (minutes != 0 || thousandths != 0))) return false;
    degrees = whole + (minutes + thousandths / 1000.0) / 60.0;
    if (hemisphere == negative) degrees = -degrees;
    return true;
}
}

IgcReplayReader::Result IgcReplayReader::readOpenFile(QFile &file, const Limits &limits,
                                                  const std::function<bool()> &canceled)
{
    Result result;
    int lineNumber = 0;
    auto fail = [&](const QString &message) -> Result {
        result.ok = false;
        result.error = QString("Line %1: %2").arg(lineNumber).arg(message);
        result.samples.clear();
        return result;
    };
    const Limits ceiling;
    if (limits.maxInputBytes <= 0 || limits.maxInputBytes > ceiling.maxInputBytes
            || limits.maxRawRecords <= 0 || limits.maxRawRecords > ceiling.maxRawRecords
            || limits.maxLineBytes < 35 || limits.maxLineBytes > ceiling.maxLineBytes
            || limits.maxExtensions < 0 || limits.maxExtensions > ceiling.maxExtensions)
        return fail("Invalid resource limits");
    if (!file.isOpen() || !file.isReadable() || file.pos() != 0) return fail("Input must be open at offset zero");
    if (canceled && canceled()) return fail("Canceled");
    if (file.size() > limits.maxInputBytes) return fail("Input size limit exceeded");

    qint64 bytesRead = 0;
    qint64 dayOffsetSeconds = 0;
    qint64 firstUnwrappedSeconds = -1;
    qint64 lastUnwrappedSeconds = -1;
    int lastSecondsOfDay = -1;
    bool seenB = false;
    bool seenI = false;
    while (!file.atEnd()) {
        if (canceled && canceled()) return fail("Canceled");
        ++lineNumber;
        // Read at most one byte beyond the accepted physical-line limit.
        QByteArray line = file.readLine(limits.maxLineBytes + 2);
        if (file.error() != QFileDevice::NoError) return fail("Input read failure");
        bytesRead += line.size();
        if (bytesRead > limits.maxInputBytes) return fail("Input size limit exceeded");
        if (line.size() > limits.maxLineBytes) return fail("Line size limit exceeded");
        while (line.endsWith('\n') || line.endsWith('\r')) line.chop(1);
        if (line.isEmpty()) continue;
        if (line.size() >= 5 && line.at(0) == 'H'
                && (line.at(1) == 'F' || line.at(1) == 'O' || line.at(1) == 'S')
                && (line.mid(2, 3) == "ALG" || line.mid(2, 3) == "ALP")) {
            const bool gps = line.mid(2, 3) == "ALG";
            altitudeMetadata(line, gps, seenB, gps ? result.gpsAltitudeMetadata
                                                : result.pressureAltitudeMetadata);
            continue;
        }
        if (line.startsWith("HFDTE")) {
            // IGC A3.2.4: HFDTEDATE:DDMMYY,NN; also retain compact
            // HFDTE legacy headers. Either form may omit the flight number.
            if (seenB) return fail("Date header after B records is unsupported");
            const QByteArray dateField = line.mid(line.startsWith("HFDTEDATE:") ? 10 : 5);
            int flightNumber = 0; // syntax only; 00 is used by non-IGC recorders
            if (dateField.size() != 6 && (dateField.size() != 9 || dateField.at(6) != ','
                    || !decimal(dateField.mid(7, 2), flightNumber)))
                return fail("Malformed HFDTE");
            int d = 0, m = 0, y = 0;
            if (!decimal(dateField.left(2), d) || !decimal(dateField.mid(2, 2), m)
                    || !decimal(dateField.mid(4, 2), y)) return fail("Malformed HFDTE date");
            const QDate date(2000 + y, m, d); // explicit 2000..2099 contract
            if (!date.isValid()) return fail("Invalid HFDTE date");
            if (result.date.isValid() && result.date != date) return fail("Conflicting date headers");
            result.date = date;
            continue;
        }
        if (line.at(0) == 'I') {
            // Definitions must precede B data; no ambiguous mid-flight schema changes.
            if (seenB) return fail("I record after B records is unsupported");
            if (seenI) return fail("Repeated I schema is unsupported");
            seenI = true;
            int count = 0;
            if (line.size() < 3 || !decimal(line.mid(1, 2), count)
                    || line.size() != 3 + count * 7) return fail("Malformed I record");
            if (count > limits.maxExtensions) return fail("Extension count limit exceeded");
            QVector<IgcReplayExtensionDefinition> definitions;
            QSet<QString> codes;
            QSet<int> columns;
            for (int i = 0; i < count; ++i) {
                const int offset = 3 + i * 7;
                int first = 0, last = 0;
                if (!decimal(line.mid(offset, 2), first)
                        || !decimal(line.mid(offset + 2, 2), last)
                        || first < 36 || last < first || last > 99)
                    return fail("Invalid I extension column range");
                const QByteArray code = line.mid(offset + 4, 3);
                for (char c : code)
                    if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')))
                        return fail("Invalid I extension code");
                const QString key = QString::fromLatin1(code);
                if (codes.contains(key)) return fail("Duplicate I extension code");
                codes.insert(key);
                for (int column = first; column <= last; ++column) {
                    if (columns.contains(column)) return fail("Overlapping I extension ranges");
                    columns.insert(column);
                }
                definitions.append({first, last, key});
            }
            result.extensionDefinitions = definitions;
            continue;
        }
        if (line.at(0) != 'B') continue; // Other metadata is not used for playback.
        seenB = true;
        if (++result.rawBRecords > limits.maxRawRecords) return fail("B record limit exceeded");
        if (line.size() < 35) return fail("Short B record");
        int h = 0, m = 0, s = 0;
        if (!decimal(line.mid(1, 2), h) || !decimal(line.mid(3, 2), m)
                || !decimal(line.mid(5, 2), s)) return fail("Malformed B time");
        const QTime time(h, m, s);
        if (!time.isValid()) return fail("Invalid B time");
        double latitude = 0.0, longitude = 0.0;
        if (!coordinate(line.mid(7, 8), 2, 90, 'N', 'S', latitude)
                || !coordinate(line.mid(15, 9), 3, 180, 'E', 'W', longitude))
            return fail("Invalid B coordinates");
        const char validity = line.at(24);
        if (validity != 'A' && validity != 'V') return fail("Invalid B fix validity");
        bool hasPressure = false, hasGps = false;
        Height pressure, gps;
        if (!altitude(line.mid(25, 5), hasPressure, pressure)
                || !altitude(line.mid(30, 5), hasGps, gps)) return fail("Invalid B altitude");
        QMap<QString, QString> extensions;
        for (const auto &definition : result.extensionDefinitions) {
            if (line.size() < definition.lastColumn) return fail("Truncated B extension");
            const QByteArray value = line.mid(definition.firstColumn - 1,
                                              definition.lastColumn - definition.firstColumn + 1);
            if (definition.code == "FXA" || definition.code == "SIU") {
                for (char c : value)
                    if (c < '0' || c > '9') return fail("Malformed known B extension");
            }
            extensions.insert(definition.code, QString::fromLatin1(value));
        }
        const int secondsOfDay = h * 3600 + m * 60 + s;
        if (lastSecondsOfDay >= 0 && secondsOfDay < lastSecondsOfDay) {
            // Conservative observable midnight crossing; arbitrary backwards
            // changes are errors, never silently mapped into a ~24-hour gap.
            if (lastSecondsOfDay >= 18 * 3600 && secondsOfDay <= 6 * 3600)
                dayOffsetSeconds += 86400;
            else
                return fail("Backwards B timestamp (not a midnight crossing)");
        }
        const qint64 unwrappedSeconds = dayOffsetSeconds + secondsOfDay;
        if (firstUnwrappedSeconds < 0) firstUnwrappedSeconds = unwrappedSeconds;
        if (lastUnwrappedSeconds >= 0) {
            const qint64 gapMs = (unwrappedSeconds - lastUnwrappedSeconds) * 1000;
            result.maximumPositiveGapMs = std::max(result.maximumPositiveGapMs, gapMs);
            if (gapMs == 0) ++result.duplicateTimestamps;
        }
        lastSecondsOfDay = secondsOfDay;
        lastUnwrappedSeconds = unwrappedSeconds;
        Coord coord;
        coord.setLat(latitude);
        coord.setLon(longitude);
        coord.setSnaptime(time);
        // Absence must not become an explicitly measured zero in legacy metadata.
        if (hasGps) coord.setGpsHeight(int(gps.toMeters()));
        const QDateTime utc = result.date.isValid()
                ? QDateTime(result.date.addDays(dayOffsetSeconds / 86400), time, Qt::UTC)
                : QDateTime();
        const IgcReplaySample sample((unwrappedSeconds - firstUnwrappedSeconds) * 1000,
                                      utc, coord,
                                      validity == 'A' ? IgcReplaySample::FixValidity::Valid
                                                      : IgcReplaySample::FixValidity::Invalid,
                                      hasPressure, pressure, hasGps, gps, extensions);
        if (validity == 'V') ++result.invalidFixRecords;
        if (!result.samples.isEmpty() && validity == 'A'
                && result.samples.last().validity() == IgcReplaySample::FixValidity::Valid
                && sample.flightTimeMs() == result.samples.last().flightTimeMs()) {
            result.samples.last() = sample; // adjacent valid duplicates: LAST wins
            ++result.coalescedValidRecords;
        } else {
            result.samples.append(sample); // never erase an invalid-fix chain break
        }
    }
    if (!file.isOpen() || file.error() != QFileDevice::NoError) return fail("Input read failure");
    if (canceled && canceled()) return fail("Canceled");
    if (result.samples.isEmpty()) return fail("No usable B records");
    result.ok = true;
    return result;
}

IgcReplayReader::Result IgcReplayReader::readFile(const QString &path, const Limits &limits)
{
    const Limits ceiling;
    if (limits.maxInputBytes <= 0 || limits.maxInputBytes > ceiling.maxInputBytes
            || limits.maxRawRecords <= 0 || limits.maxRawRecords > ceiling.maxRawRecords
            || limits.maxLineBytes < 35 || limits.maxLineBytes > ceiling.maxLineBytes
            || limits.maxExtensions < 0 || limits.maxExtensions > ceiling.maxExtensions) {
        Result r; r.error = "Line 0: Invalid resource limits"; return r;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        Result r; r.error = "Line 0: Cannot open input: " + file.errorString(); return r;
    }
    return readOpenFile(file, limits);
}
