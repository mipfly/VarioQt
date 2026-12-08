#ifndef SATELLITESTATE_H
#define SATELLITESTATE_H

#include <QByteArray>
#include <QMap>
#include <QSet>
#include <QString>
#include <QVector>

// Current GNSS satellite state built from checksum-valid NMEA GSV, GSA and GGA
// sentences. Pure value logic: no clock, timer, widget or application access.
// Every call receives a monotonic time in milliseconds from the caller.
class SatelliteState
{
public:
    enum class System : quint8 { Gps, Sbas, Galileo, Glonass, BeiDou, Qzss, NavIc };
    struct Id {
        System system;
        int number; // native number; SBAS keeps its PRN (120..158)
        bool operator<(const Id &o) const {
            return system != o.system ? system < o.system : number < o.number;
        }
        bool operator==(const Id &o) const { return system == o.system && number == o.number; }
    };
    enum class Usage { Unknown, NotUsed, Used };
    struct Satellite {
        Id id;
        int cn0;          // highest current C/N0 in dBHz, 0 when no signal group reports one
        Usage usage;
        int observations; // current signal groups listing this satellite
    };
    struct Snapshot {
        bool viewKnown = false;      // at least one current complete GSV group
        bool usageKnown = false;     // at least one current GSA list
        bool usageTruncated = false; // a GSA list was full: more satellites may be used
        int view = 0, signal = 0, used = 0;
        int fixType = 0;             // GSA navMode 1..3, 0 unavailable
        int quality = -1;            // GGA quality, -1 unavailable
        double pdop = -1, hdop = -1, vdop = -1; // -1 unavailable
        QVector<Satellite> satellites; // all in view: strongest first, then system, number
    };
    struct Diagnostics {
        quint32 rejected = 0;        // bad checksum, structure or numeric field
        quint32 unidentified = 0;    // entries whose constellation cannot be established
        quint32 discardedCycles = 0; // incomplete, out of order, conflicting or expired
    };

    static const qint64 ExpiryMs = 5000;
    static const qint64 AssemblyMs = 2000;

    // Returns true when the published state may have changed.
    bool ingest(int source, const QByteArray &line, qint64 nowMs);
    // Drops expired state; true when something published was removed.
    bool expire(qint64 nowMs);
    Snapshot snapshot(int source, qint64 nowMs) const;
    void clear();
    const Diagnostics &diagnostics() const { return mDiagnostics; }

    static QString label(const Id &id);

private:
    enum class Family { Gps = 1, Glonass = 2, Galileo = 3, BeiDou = 4, Qzss = 5, NavIc = 6 };
    struct Key {
        int source;
        QByteArray talker;
        int signal; // -1 when the sentence carries no signal identifier
        bool operator<(const Key &o) const {
            if (source != o.source) return source < o.source;
            if (talker != o.talker) return talker < o.talker;
            return signal < o.signal;
        }
    };
    struct Entry { Id id; int cn0; };
    struct Assembly {
        int total = 0, inView = 0;
        QVector<QByteArray> parts;
        QVector<Entry> entries;
        qint64 startedAt = 0;
    };
    struct Group { QVector<Entry> entries; qint64 at = 0; };
    struct UsageList { QSet<int> used; bool truncated = false; qint64 at = 0; };
    struct Fix {
        int fixType = 0, quality = -1;
        double pdop = -1, hdop = -1, vdop = -1;
        qint64 typeAt = -1, qualityAt = -1, pdopAt = -1, hdopAt = -1;
    };

    bool ingestGsv(int source, const QByteArray &line, const QVector<QByteArray> &f, qint64 nowMs);
    bool ingestGsa(int source, const QVector<QByteArray> &f, qint64 nowMs);
    bool ingestGga(int source, const QVector<QByteArray> &f, qint64 nowMs);
    bool reject() { ++mDiagnostics.rejected; return false; }
    static bool talkerFamily(const QByteArray &talker, Family &family);
    static bool identify(Family family, int number, Id &id);
    static int packed(const Id &id) { return static_cast<int>(id.system) * 1000 + id.number; }

    QMap<Key, Assembly> mAssembly;
    QMap<Key, Group> mGroups;
    QMap<QPair<int, int>, UsageList> mUsage; // (source, family)
    QMap<int, Fix> mFix;                     // per source
    Diagnostics mDiagnostics;
};

#endif // SATELLITESTATE_H
