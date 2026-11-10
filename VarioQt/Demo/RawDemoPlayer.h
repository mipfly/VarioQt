#ifndef RAWDEMOPLAYER_H
#define RAWDEMOPLAYER_H

#include <QByteArray>
#include <QString>
#include <QVector>
#include <functional>
#include <memory>

// Isolated pull producer. Own/create/destroy on a dedicated worker thread and
// call turn() from a worker QTimer (yield at least 1 ms between turns). File I/O
// is forbidden on the QCoreApplication thread. No sockets/models/effect sinks.
// Without a QCoreApplication, deterministic headless callers may drive it.
class RawDemoPlayer {
public:
    using Now = std::function<qint64()>;
    enum class State { Idle, Validating, Playing, Seeking, Stopped, Failed };
    enum class Mode { Play, Seek };
    enum class Direction { Forward, Backward };
    static constexpr qint64 SeekRate = 20;
    static constexpr qint64 IndexIntervalMs = 5000;
    enum class Error { None, Thread, Path, Open, FileType, Size, Changed,
                       Read, Framing, Sentence, Timing, Digest, Clock, Late, Canceled, Limits };
    enum class Family { Rmc, Gga, Gvar };
    enum class Origin { Demo }; // Never a LIVE/IGC source token.
    struct Limits {
        qint64 maxInputBytes;
        quint64 maxRecords;
        int recordsPerTurn, bytesPerTurn, eventsPerTurn;
        qint64 workNsPerTurn, maxGpsGapMs, maxLatenessMs;
        int maxIndexEntries;
        Limits();
    };
    struct Checkpoint {
        qint64 sourceTimeMs = 0, byteOffset = 0;
        quint64 recordIndex = 0;
    };
    struct Context {
        Origin origin = Origin::Demo;
        quint64 activation = 0, loop = 0, epoch = 0;
        Mode mode = Mode::Play;
        bool valid = false;
    };
    struct Observation {
        enum class Kind { Record, LoopBoundary, SeekBoundary };
        Kind kind = Kind::Record;
        Origin origin = Origin::Demo;
        Family family = Family::Gvar;
        quint64 activation = 0, loop = 0, epoch = 0, recordIndex = 0;
        Mode mode = Mode::Play;
        qint64 sourceTimeMs = 0, recordedUtcMs = -1;
        bool approximate = false;
        QByteArray line; // Exact complete original LF/CRLF line. No field conversions.
    };
    struct Turn {
        QVector<Observation> observations;
        int recordsRead = 0, bytesRead = 0;
        bool budgetExpired = false;
        qint64 waitMs = 0; // Suggested delay, not a relative source-time accumulator.
    };
    explicit RawDemoPlayer(Now monotonicMs = Now(), Now workNs = Now());
    ~RawDemoPlayer();
    RawDemoPlayer(const RawDemoPlayer &) = delete;
    RawDemoPlayer &operator=(const RawDemoPlayer &) = delete;

    // Opens only; all content validation is streamed by turn(), before output.
    bool begin(const QString &path, const Limits &limits = Limits(),
               const QByteArray &expectedSha256 = QByteArray());
    Turn turn();
    bool beginSeek(Direction direction); // Also permits a held-seek direction change.
    bool updateSeek(); // Uses the injected monotonic clock; no file I/O.
    bool endSeek();    // Freezes target immediately; worker resolves it, then PLAY 1x.
    void stop();       // Owner-thread cleanup; closes descriptor, retires all state.
    void requestStop(); // The ONLY foreign-thread API; cooperative atomic cancel.
    State state() const;
    Error error() const;
    int speed() const;
    Context context() const;
    bool releasePending() const;
    qint64 currentSourcePosition() const;
    qint64 sourceDuration() const;
    qint64 resolvedPositionMs() const;
    const QVector<Checkpoint> &seekIndex() const;
    qint64 indexMemoryBytes() const;
    quint64 activation() const;
    quint64 loop() const;
    qint64 positionMs() const; // -1 on invalid monotonic input, no wall-clock dependence.
    qint64 durationMs() const;
    QByteArray sha256() const;
private:
    class Impl;
    std::unique_ptr<Impl> d;
};
#endif
