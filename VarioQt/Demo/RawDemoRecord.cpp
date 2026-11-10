#include "RawDemoRecord.h"
#include <QDateTime>
#include <cmath>
#include <limits>

namespace RawDemoRecord {
using Error = RawDemoPlayer::Error;
namespace {
bool digits(const QByteArray &s) {
    if (s.isEmpty()) return false;
    for (char c : s) if (c < '0' || c > '9') return false;
    return true;
}
bool number(const QByteArray &s, double *value = nullptr) {
    int i = 0, count = 0, dots = 0;
    if (s.startsWith('-') || s.startsWith('+')) ++i;
    for (; i < s.size(); ++i) {
        if (s[i] == '.') ++dots;
        else if (s[i] >= '0' && s[i] <= '9') ++count;
        else return false;
    }
    bool ok = false;
    const double v = s.toDouble(&ok);
    if (!count || dots > 1 || !ok || !std::isfinite(v)
            || std::abs(v) > std::numeric_limits<float>::max()) return false;
    if (value) *value = v;
    return true;
}
bool integer(const QByteArray &s, int *value = nullptr) {
    const QByteArray unsignedPart = s.startsWith('-') || s.startsWith('+') ? s.mid(1) : s;
    bool ok = false;
    const int v = s.toInt(&ok);
    if (!digits(unsignedPart) || !ok) return false;
    if (value) *value = v;
    return true;
}
QTime utcTime(const QByteArray &s) {
    // Same UTC units as the existing adapter, with explicit millisecond framing.
    const auto parts = s.split('.');
    if (parts.size() > 2 || parts[0].size() != 6 || !digits(parts[0])) return {};
    int ms = 0;
    if (parts.size() == 2) {
        if (parts[1].size() > 3 || !digits(parts[1])) return {};
        ms = parts[1].leftJustified(3, '0').toInt();
    }
    return QTime(parts[0].mid(0,2).toInt(), parts[0].mid(2,2).toInt(),
                 parts[0].mid(4,2).toInt(), ms);
}
bool coordinate(const QByteArray &n, const QByteArray &hemisphere, bool latitude) {
    double v = 0;
    return number(n, &v) && v >= 0 && std::fmod(v,100) < 60
        && v <= (latitude ? 9000 : 18000)
        && (latitude ? hemisphere == "N" || hemisphere == "S"
                     : hemisphere == "E" || hemisphere == "W");
}
}
// Admission/framing only. No engineering-unit/model interpretation is duplicated.
Error inspect(const QByteArray &line, Timeline &t, qint64 maxGap,
              RawDemoPlayer::Observation &out) {
    if (line.size() > 256 || !line.endsWith('\n')) return Error::Framing;
    QByteArray text = line.left(line.size()-1);
    if (text.endsWith('\r')) text.chop(1);
    for (char c : text) if (c < 32 || c > 126) return Error::Framing;
    const int star = text.indexOf('*');
    bool checksum = false;
    if (star >= 0) {
        if (star != text.size()-3 || text.lastIndexOf('*') != star) return Error::Framing;
        const auto hex = text.mid(star+1);
        for (char c : hex) if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')
                                  || (c >= 'A' && c <= 'F'))) return Error::Framing;
        bool ok = false;
        const uint expected = hex.toUInt(&ok,16);
        unsigned char actual = 0;
        for (int i = 1; i < star; ++i) actual ^= static_cast<unsigned char>(text[i]);
        if (!ok || expected != actual) return Error::Framing;
        checksum = true;
        text.truncate(star);
    }
    const auto f = text.split(',');
    if (f.size() > 20) return Error::Sentence;
    const auto type = f.value(0);
    out.line = line;
    out.recordedUtcMs = -1;
    out.approximate = false;
    if (type == "$GNRMC") {
        if (!checksum || f.size() < 10 || f.size() > 14 || (f[2] != "A" && f[2] != "V")
                || f[9].size() != 6 || !digits(f[9])) return Error::Sentence;
        const QTime time = utcTime(f[1]);
        const QDate date(2000+f[9].mid(4,2).toInt(), f[9].mid(2,2).toInt(), f[9].left(2).toInt());
        if (!date.isValid() || !time.isValid()) return Error::Timing;
        double speed = 0, course = 0;
        if ((!f[7].isEmpty() && (!number(f[7],&speed) || speed < 0))
                || (!f[8].isEmpty() && (!number(f[8],&course) || course < 0 || course >= 360)))
            return Error::Sentence;
        if (f[2] == "A" && (f[7].isEmpty() || !coordinate(f[3],f[4],true)
                                         || !coordinate(f[5],f[6],false))) return Error::Sentence;
        const qint64 utc = QDateTime(date,time,Qt::UTC).toMSecsSinceEpoch();
        if (t.last >= 0 && (utc < t.last || utc-t.last > maxGap)) return Error::Timing;
        if (t.first < 0) t.first = utc;
        if (t.last >= 0 && utc > t.last) t.step = utc-t.last;
        t.last = utc;
        out.family = RawDemoPlayer::Family::Rmc;
        out.recordedUtcMs = utc;
    } else if (type == "$GNGGA") {
        int quality = 0, satellites = 0;
        if (!checksum || f.size() < 13 || f.size() > 15 || !integer(f[6],&quality)
                || quality < 0 || quality > 8 || !integer(f[7],&satellites)
                || satellites < 0 || satellites > 99) return Error::Sentence;
        const QTime time = utcTime(f[1]);
        if (t.last < 0 || !time.isValid() || time != QDateTime::fromMSecsSinceEpoch(t.last,Qt::UTC).time())
            return Error::Timing; // GGA belongs to the preceding RMC epoch, including midnight.
        double altitude = 0, hdop = 0;
        if ((!f[8].isEmpty() && (!number(f[8],&hdop) || hdop < 0))
                || (!f[9].isEmpty() && (!number(f[9],&altitude) || std::abs(altitude) >= 100000))
                || (!f[11].isEmpty() && !number(f[11]))) return Error::Sentence;
        if (quality > 0 && (!coordinate(f[2],f[3],true) || !coordinate(f[4],f[5],false)
                || f[9].isEmpty() || f[10] != "M" || (!f[11].isEmpty() && f[12] != "M")))
            return Error::Sentence;
        out.family = RawDemoPlayer::Family::Gga;
        out.recordedUtcMs = t.last;
    } else if (type == "$GVAR") {
        if (f.size() < 5 || f.size() > 11 || !integer(f[2])) return Error::Sentence;
        for (int i = 1; i < f.size(); ++i) if (!number(f[i])) return Error::Sentence;
        out.family = RawDemoPlayer::Family::Gvar;
        out.approximate = true;
    } else return Error::Sentence; // No commands, metadata, battery, raw IMU or ancillary traffic.
    out.sourceTimeMs = t.first < 0 ? 0 : t.last-t.first;
    ++t.count;
    return Error::None;
}
}
