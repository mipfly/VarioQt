#include "SatelliteState.h"

#include <QPair>
#include <algorithm>

namespace {

// "$...*hh" with a correct XOR checksum; trailing CR/LF is the only decoration.
bool checkedFields(QByteArray line, QVector<QByteArray> &fields)
{
    while (line.endsWith('\n') || line.endsWith('\r')) line.chop(1);
    const int n = line.size();
    if (n < 10 || n > 128 || line.at(0) != '$' || line.at(n - 3) != '*') return false;
    unsigned char sum = 0;
    for (int i = 1; i < n - 3; ++i) {
        const char c = line.at(i);
        if (c < 0x20 || c > 0x7e || c == '$' || c == '*') return false;
        sum ^= static_cast<unsigned char>(c);
    }
    bool ok = false;
    const QByteArray hex = line.right(2);
    if (hex.at(0) == ' ' || hex.at(0) == '+' || hex.at(0) == '-') return false;
    if (hex.toUInt(&ok, 16) != sum || !ok) return false;
    fields.clear();
    for (const QByteArray &field : line.left(n - 3).split(',')) fields.append(field);
    return true;
}

bool number(const QByteArray &field, int low, int high, int &value)
{
    if (field.isEmpty() || field.size() > 4) return false;
    for (int i = 0; i < field.size(); ++i) {
        const char c = field.at(i);
        if ((c < '0' || c > '9') && !(c == '-' && i == 0 && field.size() > 1)) return false;
    }
    value = field.toInt();
    return value >= low && value <= high;
}

// Empty, zero and the receiver's 99.99 sentinel all mean "unavailable".
bool dilution(const QByteArray &field, double &value)
{
    value = -1;
    if (field.isEmpty()) return true;
    int dots = 0;
    for (const char c : field) {
        if (c == '.') ++dots;
        else if (c < '0' || c > '9') return false;
    }
    bool ok = false;
    const double parsed = field.toDouble(&ok);
    if (!ok || dots > 1) return false;
    if (parsed > 0 && parsed < 99.985) value = parsed;
    return true;
}

} // namespace

bool SatelliteState::talkerFamily(const QByteArray &talker, Family &family)
{
    if (talker == "GP") family = Family::Gps;
    else if (talker == "GL") family = Family::Glonass;
    else if (talker == "GA") family = Family::Galileo;
    else if (talker == "GB" || talker == "BD") family = Family::BeiDou;
    else if (talker == "GQ") family = Family::Qzss;
    else if (talker == "GI") family = Family::NavIc;
    else return false; // GN names no constellation
    return true;
}

// NMEA satellite numbering, strict and u-blox extended (SPG 5.10 interface
// description, table 3). Anything outside the documented ranges stays unknown.
bool SatelliteState::identify(Family family, int n, Id &id)
{
    const auto set = [&id](System s, int value) { id.system = s; id.number = value; return true; };
    switch (family) {
    case Family::Gps:
        if (n >= 1 && n <= 32) return set(System::Gps, n);
        if (n >= 33 && n <= 64) return set(System::Sbas, n + 87);
        if (n >= 152 && n <= 158) return set(System::Sbas, n);
        if (n >= 193 && n <= 202) return set(System::Qzss, n - 192);
        break;
    case Family::Glonass:
        if (n >= 65 && n <= 96) return set(System::Glonass, n - 64);
        break;
    case Family::Galileo:
        if (n >= 1 && n <= 36) return set(System::Galileo, n);
        if (n >= 301 && n <= 336) return set(System::Galileo, n - 300);
        break;
    case Family::BeiDou:
        if (n >= 1 && n <= 63) return set(System::BeiDou, n);
        if (n >= 401 && n <= 463) return set(System::BeiDou, n - 400);
        break;
    case Family::Qzss:
        if (n >= 1 && n <= 10) return set(System::Qzss, n);
        if (n >= 193 && n <= 202) return set(System::Qzss, n - 192);
        break;
    case Family::NavIc:
        if (n >= 1 && n <= 14) return set(System::NavIc, n);
        break;
    }
    return false;
}

QString SatelliteState::label(const Id &id)
{
    static const char *const names[] = { "GPS", "SBS", "GAL", "GLO", "BDS", "QZS", "NIC" };
    return QString("%1%2").arg(names[static_cast<int>(id.system)])
                          .arg(id.number, 2, 10, QChar('0'));
}

bool SatelliteState::ingest(int source, const QByteArray &line, qint64 nowMs)
{
    if (line.size() < 7 || line.at(0) != '$') return false;
    const QByteArray type = line.mid(3, 3);
    if (line.at(6) != ',' || (type != "GSV" && type != "GSA" && type != "GGA")) return false;
    const bool removed = expire(nowMs);
    QVector<QByteArray> fields;
    if (!checkedFields(line, fields)) { reject(); return removed; }
    bool changed = false;
    if (type == "GSV") changed = ingestGsv(source, line.trimmed(), fields, nowMs);
    else if (type == "GSA") changed = ingestGsa(source, fields, nowMs);
    else changed = ingestGga(source, fields, nowMs);
    return changed || removed;
}

// $ttGSV,numMsg,msgNum,numSV{,svid,elv,az,cno}[,signalId]
bool SatelliteState::ingestGsv(int source, const QByteArray &line, const QVector<QByteArray> &f,
                               qint64 nowMs)
{
    Family family;
    const QByteArray talker = f.at(0).mid(1, 2);
    if (!talkerFamily(talker, family)) return reject(); // includes GN, not allowed in GSV
    int total = 0, index = 0, inView = 0;
    if (f.size() < 4 || !number(f.at(1), 1, 9, total) || !number(f.at(2), 1, total, index)
            || !number(f.at(3), 0, 36, inView) || total != qMax(1, (inView + 3) / 4))
        return reject();
    const int rest = f.size() - 4;
    const int expected = qMin(4, inView - 4 * (index - 1));
    if (rest % 4 > 1 || rest / 4 != expected) return reject();
    int signal = -1;
    if (rest % 4 == 1) {
        bool ok = false;
        if (f.last().size() != 1) return reject();
        signal = f.last().toInt(&ok, 16);
        if (!ok) return reject();
    }

    QVector<Entry> entries;
    quint32 unknown = 0;
    for (int i = 0; i < expected; ++i) {
        const int at = 4 + 4 * i;
        int prn = 0, elevation = 0, azimuth = 0, cn0 = 0;
        if (!f.at(at).isEmpty() && !number(f.at(at), 0, 999, prn)) return reject();
        if (!f.at(at + 1).isEmpty() && !number(f.at(at + 1), -90, 90, elevation)) return reject();
        if (!f.at(at + 2).isEmpty() && !number(f.at(at + 2), 0, 360, azimuth)) return reject();
        if (!f.at(at + 3).isEmpty() && !number(f.at(at + 3), 0, 99, cn0)) return reject();
        Entry entry;
        entry.cn0 = cn0;
        if (!f.at(at).isEmpty() && identify(family, prn, entry.id)) entries.append(entry);
        else ++unknown;
    }

    const Key key{source, talker, signal};
    auto it = mAssembly.find(key);
    if (index == 1) {
        if (it != mAssembly.end()) {
            if (it->parts.size() == 1 && it->parts.first() == line) return false;
            ++mDiagnostics.discardedCycles;
            mAssembly.erase(it);
        }
        Assembly fresh;
        fresh.total = total;
        fresh.inView = inView;
        fresh.startedAt = nowMs;
        it = mAssembly.insert(key, fresh);
    } else {
        if (it == mAssembly.end()) { ++mDiagnostics.discardedCycles; return false; }
        if (index <= it->parts.size() && it->parts.at(index - 1) == line) return false;
        if (index != it->parts.size() + 1 || total != it->total || inView != it->inView) {
            ++mDiagnostics.discardedCycles;
            mAssembly.erase(it);
            return false;
        }
    }
    mDiagnostics.unidentified += unknown;
    it->parts.append(line);
    it->entries += entries;
    if (it->parts.size() < it->total) return false;

    Group &group = mGroups[key]; // atomic replacement, also by an empty cycle
    group.entries = it->entries;
    group.at = nowMs;
    mAssembly.erase(it);
    return true;
}

// $ttGSA,opMode,navMode,svid x12,PDOP,HDOP,VDOP[,systemId]
bool SatelliteState::ingestGsa(int source, const QVector<QByteArray> &f, qint64 nowMs)
{
    if (f.size() != 18 && f.size() != 19) return reject();
    const QByteArray talker = f.at(0).mid(1, 2);
    Family family = Family::Gps;
    bool familyKnown = talker != "GN" && talkerFamily(talker, family);
    if (!familyKnown && talker != "GN") return reject();
    if (f.size() == 19) {
        int system = 0;
        if (!number(f.at(18), 1, 6, system)) return reject();
        family = static_cast<Family>(system);
        familyKnown = true;
    }
    int mode = 0;
    double pdop, hdop, vdop;
    if (!number(f.at(2), 1, 3, mode) || !dilution(f.at(15), pdop)
            || !dilution(f.at(16), hdop) || !dilution(f.at(17), vdop))
        return reject();

    UsageList list;
    list.at = nowMs;
    int listed = 0;
    quint32 unknown = 0;
    for (int i = 3; i < 15; ++i) {
        if (f.at(i).isEmpty()) continue;
        int prn = 0;
        if (!number(f.at(i), 1, 999, prn)) return reject();
        ++listed;
        Id id;
        if (familyKnown && identify(family, prn, id)) {
            if (mode >= 2) list.used.insert(packed(id));
        } else {
            ++unknown;
        }
    }
    list.truncated = mode >= 2 && listed == 12;
    mDiagnostics.unidentified += unknown;
    // Without a constellation the list proves nothing about any satellite.
    if (familyKnown) mUsage.insert(qMakePair(source, static_cast<int>(family)), list);

    Fix &fix = mFix[source];
    fix.fixType = mode;
    fix.typeAt = nowMs;
    fix.pdop = pdop;
    fix.vdop = vdop;
    fix.pdopAt = nowMs;
    fix.hdop = hdop;
    fix.hdopAt = nowMs;
    return true;
}

bool SatelliteState::ingestGga(int source, const QVector<QByteArray> &f, qint64 nowMs)
{
    const QByteArray talker = f.at(0).mid(1, 2);
    if (talker != "GP" && talker != "GN") return false;
    int quality = -1;
    double hdop;
    if (f.size() < 15 || (!f.at(6).isEmpty() && !number(f.at(6), 0, 8, quality))
            || !dilution(f.at(8), hdop))
        return reject();
    Fix &fix = mFix[source];
    fix.quality = quality;
    fix.qualityAt = nowMs;
    fix.hdop = hdop;
    fix.hdopAt = nowMs;
    return true;
}

bool SatelliteState::expire(qint64 nowMs)
{
    bool removed = false;
    for (auto it = mAssembly.begin(); it != mAssembly.end();) {
        if (nowMs - it->startedAt >= AssemblyMs) {
            ++mDiagnostics.discardedCycles;
            it = mAssembly.erase(it);
        } else ++it;
    }
    for (auto it = mGroups.begin(); it != mGroups.end();) {
        if (nowMs - it->at >= ExpiryMs) { it = mGroups.erase(it); removed = true; }
        else ++it;
    }
    for (auto it = mUsage.begin(); it != mUsage.end();) {
        if (nowMs - it->at >= ExpiryMs) { it = mUsage.erase(it); removed = true; }
        else ++it;
    }
    for (auto it = mFix.begin(); it != mFix.end();) {
        const qint64 latest = qMax(it->typeAt, qMax(it->qualityAt, qMax(it->pdopAt, it->hdopAt)));
        if (nowMs - latest >= ExpiryMs) { it = mFix.erase(it); removed = true; }
        else ++it;
    }
    return removed;
}

SatelliteState::Snapshot SatelliteState::snapshot(int source, qint64 nowMs) const
{
    Snapshot result;
    const auto current = [nowMs](qint64 at) { return at >= 0 && nowMs - at < ExpiryMs; };

    QMap<Id, Satellite> merged;
    for (auto it = mGroups.constBegin(); it != mGroups.constEnd(); ++it) {
        if (it.key().source != source || !current(it->at)) continue;
        result.viewKnown = true;
        QSet<int> inGroup; // the receiver may repeat a satellite within one cycle
        for (const Entry &entry : it->entries) {
            auto found = merged.find(entry.id);
            if (found == merged.end())
                found = merged.insert(entry.id, Satellite{entry.id, 0, Usage::Unknown, 0});
            found->cn0 = qMax(found->cn0, entry.cn0);
            if (!inGroup.contains(packed(entry.id))) ++found->observations;
            inGroup.insert(packed(entry.id));
        }
    }

    QSet<int> used;
    QMap<int, bool> complete; // family -> its current list is not truncated
    for (auto it = mUsage.constBegin(); it != mUsage.constEnd(); ++it) {
        if (it.key().first != source || !current(it->at)) continue;
        result.usageKnown = true;
        result.usageTruncated = result.usageTruncated || it->truncated;
        used.unite(it->used);
        complete.insert(it.key().second, !it->truncated);
    }
    result.used = used.size();

    for (Satellite satellite : merged) {
        Family family = Family::Gps;
        switch (satellite.id.system) {
        case System::Gps: case System::Sbas: family = Family::Gps; break;
        case System::Glonass: family = Family::Glonass; break;
        case System::Galileo: family = Family::Galileo; break;
        case System::BeiDou: family = Family::BeiDou; break;
        case System::Qzss: family = Family::Qzss; break;
        case System::NavIc: family = Family::NavIc; break;
        }
        if (used.contains(packed(satellite.id))) satellite.usage = Usage::Used;
        else if (complete.value(static_cast<int>(family), false)) satellite.usage = Usage::NotUsed;
        if (satellite.cn0 > 0) ++result.signal;
        result.satellites.append(satellite);
    }
    result.view = result.satellites.size();
    std::sort(result.satellites.begin(), result.satellites.end(),
              [](const Satellite &a, const Satellite &b) {
                  return a.cn0 != b.cn0 ? a.cn0 > b.cn0 : a.id < b.id;
              });

    const auto fix = mFix.constFind(source);
    if (fix != mFix.constEnd()) {
        if (current(fix->typeAt)) result.fixType = fix->fixType;
        if (current(fix->qualityAt)) result.quality = fix->quality;
        if (current(fix->pdopAt)) { result.pdop = fix->pdop; result.vdop = fix->vdop; }
        if (current(fix->hdopAt)) result.hdop = fix->hdop;
    }
    return result;
}

void SatelliteState::clear()
{
    mAssembly.clear();
    mGroups.clear();
    mUsage.clear();
    mFix.clear();
}
