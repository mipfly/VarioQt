#include "RawDemoPlayer.h"
#include "RawDemoRecord.h"
#include "Replay/ReplayClock.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QThread>
#include <atomic>
#include <cmath>
#include <limits>
#ifndef Q_OS_WIN
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace {
using Error = RawDemoPlayer::Error;
#ifndef Q_OS_WIN
bool sameFile(const struct stat &a, const struct stat &b) {
    return a.st_dev == b.st_dev && a.st_ino == b.st_ino && a.st_size == b.st_size
        && a.st_mtim.tv_sec == b.st_mtim.tv_sec && a.st_mtim.tv_nsec == b.st_mtim.tv_nsec
        && a.st_ctim.tv_sec == b.st_ctim.tv_sec && a.st_ctim.tv_nsec == b.st_ctim.tv_nsec;
}
#endif
bool hexDigest(const QByteArray &s) {
    if (s.size() != 64) return false;
    for (char c : s) if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}

}

constexpr qint64 RawDemoPlayer::SeekRate;
constexpr qint64 RawDemoPlayer::IndexIntervalMs;

RawDemoPlayer::Limits::Limits()
    : maxInputBytes(64*1024*1024), maxRecords(2000000), recordsPerTurn(64),
      bytesPerTurn(8192), eventsPerTurn(32), workNsPerTurn(2000000),
      maxGpsGapMs(60000), maxLatenessMs(30000), maxIndexEntries(16384) {}

class RawDemoPlayer::Impl {
public:
    Impl(Now now, Now work) : clock(std::move(now)), workNow(std::move(work)),
        hash(QCryptographicHash::Sha256), owner(QThread::currentThread()) {
        workTimer.start();
        if (!workNow) workNow = [this] { return workTimer.nsecsElapsed(); };
    }
    ReplayClock clock; // Unchanged IGC utility, used only at 1x monotonic rate.
    Now workNow;
    QElapsedTimer workTimer;
    QCryptographicHash hash;
    QThread *owner;
    QFile file;
    QByteArray path, expected, digest;
#ifndef Q_OS_WIN
    struct stat identity {};
    qint64 fileSize() const { return qint64(identity.st_size); }
#else
    QString winPath;
    qint64 winSize = 0;
    qint64 fileSize() const { return winSize; }
#endif
    std::atomic<bool> cancel{false};
    Limits limits;
    State state = State::Idle;
    Error error = Error::None;
    RawDemoRecord::Timeline timeline, scanTimeline;
    Observation pending, candidateRmc, candidateGga;
    bool hasPending = false, boundary = false, wholePass = true;
    Observation::Kind boundaryKind = Observation::Kind::LoopBoundary;
    quint64 activation = 0, loop = 0, index = 0, epoch = 0;
    qint64 duration = 0, firstUtc = -1, lastSource = 0;
    qint64 held = 0, anchor = 0, loopBase = 0, lastReal = 0;
    QVector<Checkpoint> checkpoints;
    Direction direction = Direction::Forward;
    qint64 seekBase = 0, seekAnchor = 0, desired = 0, scannedTarget = -1;
    qint64 resolved = 0, candidateOffset = -1;
    quint64 candidateIndex = 0;
    bool scanning = false, finishing = false, haveGga = false;
    QVector<Observation> seekOutput; // At most boundary + one original RMC/GGA pair.
    int outputIndex = 0;
    bool worker() const {
        return QThread::currentThread() == owner && (!QCoreApplication::instance()
            || owner != QCoreApplication::instance()->thread());
    }
    bool fail(Error e) {
        file.close(); hasPending = boundary = scanning = false; seekOutput.clear(); clock.stop();
        error = e; state = State::Failed; return false;
    }
    bool nextEpoch() {
        if (epoch == std::numeric_limits<quint64>::max()) return fail(Error::Limits);
        ++epoch; return true;
    }
    bool stable() const {
#ifdef Q_OS_WIN
        const QFileInfo fi(winPath);
        return fi.exists() && fi.isFile() && !fi.isSymLink() && fi.size() == winSize && file.isOpen();
#else
        struct stat named, opened;
        return !::lstat(path.constData(),&named) && !::fstat(file.handle(),&opened)
            && S_ISREG(named.st_mode) && sameFile(identity,named) && sameFile(identity,opened);
#endif
    }
    qint64 elapsedAt(qint64 real) const {
        if (real < lastReal || real < anchor || real-anchor > std::numeric_limits<qint64>::max()-held)
            return -1;
        return held+real-anchor;
    }
    qint64 seekAt(qint64 real) const {
        if (real < lastReal || real < seekAnchor) return -1;
        if (finishing) return desired;
        const qint64 delta = real-seekAnchor;
        const qint64 room = direction == Direction::Forward ? lastSource-seekBase : seekBase;
        if (delta > room/SeekRate) return direction == Direction::Forward ? lastSource : 0;
        return direction == Direction::Forward ? seekBase+delta*SeekRate : seekBase-delta*SeekRate;
    }
    void stamp(Observation &o) const {
        o.activation = activation; o.loop = loop; o.epoch = epoch;
        o.mode = state == State::Seeking ? Mode::Seek : Mode::Play;
    }
    void rewindTimeline() { timeline = RawDemoRecord::Timeline(); hasPending = false; hash.reset(); index = 0; }
    bool addCheckpoint(const Observation &record, qint64 offset, quint64 ordinal) {
        if (record.family != Family::Rmc || (!checkpoints.isEmpty()
                && record.sourceTimeMs-checkpoints.last().sourceTimeMs < IndexIntervalMs)) return true;
        if (checkpoints.size() >= limits.maxIndexEntries) return fail(Error::Limits);
        if (checkpoints.size() == checkpoints.capacity())
            checkpoints.reserve(qMin(limits.maxIndexEntries,qMax(16,checkpoints.capacity()*2)));
        if (checkpoints.capacity() > limits.maxIndexEntries) return fail(Error::Limits);
        Checkpoint cp; cp.sourceTimeMs = record.sourceTimeMs; cp.byteOffset = offset; cp.recordIndex = ordinal;
        checkpoints.append(cp); return true;
    }
    bool startScan() {
        int lo = 0, hi = checkpoints.size();
        while (lo < hi) { const int mid = lo+(hi-lo)/2;
            if (checkpoints[mid].sourceTimeMs <= desired) lo = mid+1; else hi = mid; }
        if (!lo) return fail(Error::Timing);
        const auto cp = checkpoints[lo-1];
        if (!file.seek(cp.byteOffset)) return fail(Error::Read);
        scanTimeline = RawDemoRecord::Timeline(); scanTimeline.first = firstUtc; scanTimeline.count = cp.recordIndex;
        scannedTarget = desired; candidateOffset = -1; haveGga = false; scanning = true;
        seekOutput.clear(); outputIndex = 0;
        return nextEpoch();
    }
    bool finishScan(qint64 real) {
        scanning = false;
        if (candidateOffset < 0) return fail(Error::Timing);
        resolved = candidateRmc.sourceTimeMs;
        if (finishing) {
            if (!file.seek(candidateOffset) || !nextEpoch()) return fail(Error::Read);
            rewindTimeline(); timeline.first = firstUtc; timeline.count = candidateIndex; index = candidateIndex;
            held = resolved; anchor = lastReal = real; loopBase = 0; wholePass = false;
            boundaryKind = Observation::Kind::SeekBoundary; boundary = true; state = State::Playing;
            finishing = false;
        } else {
            Observation b; b.kind = Observation::Kind::SeekBoundary; b.sourceTimeMs = resolved; stamp(b);
            stamp(candidateRmc); seekOutput.append(b); seekOutput.append(candidateRmc);
            if (haveGga) { stamp(candidateGga); seekOutput.append(candidateGga); }
        }
        return true;
    }
};

RawDemoPlayer::RawDemoPlayer(Now now, Now work) : d(new Impl(std::move(now),std::move(work))) {}
RawDemoPlayer::~RawDemoPlayer() = default;
bool RawDemoPlayer::begin(const QString &path, const Limits &limits, const QByteArray &expected) {
    if (!d->worker()) {
        if (QThread::currentThread() == d->owner) d->fail(Error::Thread);
        return false;
    }
    stop(); d->limits = limits;
    if (limits.maxInputBytes < 1 || limits.maxInputBytes > 64*1024*1024
            || !limits.maxRecords || limits.maxRecords > 2000000
            || limits.recordsPerTurn < 1 || limits.recordsPerTurn > 256
            || limits.bytesPerTurn < 256 || limits.bytesPerTurn > 65536
            || limits.eventsPerTurn < 1 || limits.eventsPerTurn > 32
            || limits.workNsPerTurn < 1 || limits.workNsPerTurn > 20000000
            || limits.maxGpsGapMs < 1 || limits.maxGpsGapMs > 60000
            || limits.maxLatenessMs < 1 || limits.maxLatenessMs > 60000
            || limits.maxIndexEntries < 1 || limits.maxIndexEntries > 16384) return d->fail(Error::Limits);
    if (d->activation == std::numeric_limits<quint64>::max() || !d->nextEpoch()) return d->fail(Error::Limits);
    ++d->activation;
    if (path.isEmpty() || path.size() > 4096 || path.contains(QChar(0))) return d->fail(Error::Path);
    d->path = QFile::encodeName(path);
    if (d->path.size() > 4096 || (!expected.isEmpty() && !hexDigest(expected))) return d->fail(Error::Path);
#ifdef Q_OS_WIN
    const QFileInfo fi(path);
    if (!fi.exists()) return d->fail(Error::Open);
    if (fi.isSymLink() || !fi.isFile()) return d->fail(Error::FileType);
    if (fi.size() <= 0 || fi.size() > limits.maxInputBytes) return d->fail(Error::Size);
    d->winPath = path;
    d->winSize = fi.size();
    d->file.setFileName(path);
    if (!d->file.open(QIODevice::ReadOnly | QIODevice::Unbuffered)) return d->fail(Error::Open);
#else
    if (::lstat(d->path.constData(),&d->identity)) return d->fail(Error::Open);
    if (!S_ISREG(d->identity.st_mode)) return d->fail(Error::FileType);
    if (d->fileSize() <= 0 || d->fileSize() > limits.maxInputBytes) return d->fail(Error::Size);
    const int fd = ::open(d->path.constData(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    if (fd < 0) return d->fail(Error::Open);
    if (!d->file.open(fd,QIODevice::ReadOnly|QIODevice::Unbuffered,QFileDevice::AutoCloseHandle)) {
        ::close(fd); return d->fail(Error::Open);
    }
#endif
    if (!d->stable()) return d->fail(Error::Changed);
    d->expected = expected; d->state = State::Validating; return true;
}

RawDemoPlayer::Turn RawDemoPlayer::turn() {
    Turn turn;
    if (!d->worker()) return turn;
    if (d->state != State::Validating && d->state != State::Playing && d->state != State::Seeking) return turn;
    if (d->cancel.load()) { stop(); d->error = Error::Canceled; return turn; }
    if (!d->stable()) { d->fail(Error::Changed); return turn; }
    const qint64 began = d->workNow();
    if (began < 0) { d->fail(Error::Clock); return turn; }
    while (d->state == State::Validating || d->state == State::Playing || d->state == State::Seeking) {
        if (d->cancel.load()) { stop(); d->error = Error::Canceled; turn.observations.clear(); break; }
        const qint64 work = d->workNow();
        if (work < began) { d->fail(Error::Clock); break; }
        if (work-began >= d->limits.workNsPerTurn || turn.recordsRead >= d->limits.recordsPerTurn
                || turn.bytesRead+256 > d->limits.bytesPerTurn
                || turn.observations.size() >= d->limits.eventsPerTurn) { turn.budgetExpired = true; break; }
        qint64 elapsed = 0, real = 0;
        if (d->state != State::Validating) {
            real = d->clock.elapsedMs();
            elapsed = d->state == State::Seeking ? d->seekAt(real) : d->elapsedAt(real);
            if (elapsed < 0) { d->fail(Error::Clock); break; }
            d->lastReal = real;
        }
        if (d->state == State::Seeking) {
            d->desired = elapsed;
            if (d->outputIndex < d->seekOutput.size()) {
                turn.observations.append(d->seekOutput[d->outputIndex++]); continue;
            }
            if (!d->seekOutput.isEmpty()) { d->seekOutput.clear(); d->outputIndex = 0; break; }
            if (!d->scanning) {
                if (!d->finishing && d->scannedTarget == d->desired) { turn.waitMs = 10; break; }
                if (!turn.observations.isEmpty()) break; // Never mix epochs in a batch.
                if (!d->startScan()) break;
            }
            if (d->file.pos() == d->fileSize()) { d->finishScan(real); break; }
            const qint64 offset = d->file.pos();
            const QByteArray line = d->file.readLine(257);
            ++turn.recordsRead; turn.bytesRead += line.size();
            if (line.isEmpty() || d->file.error() != QFileDevice::NoError) { d->fail(Error::Read); break; }
            if (!d->stable()) { d->fail(Error::Changed); break; }
            if (!line.endsWith('\n') || line.size() > 256) { d->fail(Error::Framing); break; }
            if (line.startsWith("$GVAR,")) { ++d->scanTimeline.count; continue; } // No GVAR field decoding/scheduling.
            const quint64 ordinal = d->scanTimeline.count;
            Observation record;
            const auto error = RawDemoRecord::inspect(line,d->scanTimeline,d->limits.maxGpsGapMs,record);
            if (error != Error::None) { d->fail(error); break; }
            record.recordIndex = ordinal;
            if (record.family == Family::Rmc) {
                if (record.sourceTimeMs > d->scannedTarget) { d->finishScan(real); break; }
                d->candidateRmc = record; d->candidateOffset = offset; d->candidateIndex = ordinal; d->haveGga = false;
            } else if (record.family == Family::Gga && d->candidateOffset >= 0 && !d->haveGga) {
                d->candidateGga = record; d->haveGga = true;
            }
            continue;
        }
        if (d->state == State::Playing) {
            if (d->boundary) {
                Observation b; b.kind = d->boundaryKind;
                b.sourceTimeMs = d->boundaryKind == Observation::Kind::SeekBoundary ? d->resolved : 0;
                d->stamp(b); turn.observations.append(b); d->boundary = false; continue;
            }
            if (d->hasPending) {
                const qint64 relative = elapsed-d->loopBase;
                if (relative < d->pending.sourceTimeMs) { turn.waitMs = d->pending.sourceTimeMs-relative; break; }
                if (relative-d->pending.sourceTimeMs > d->limits.maxLatenessMs) { d->fail(Error::Late); break; }
                d->stamp(d->pending); d->pending.recordIndex = d->index++;
                turn.observations.append(d->pending); d->hasPending = false; continue;
            }
        }
        if (d->file.pos() == d->fileSize()) {
            if (!d->stable()) { d->fail(Error::Changed); break; }
            const QByteArray digest = d->hash.result().toHex();
            if (d->state == State::Validating) {
                if (d->timeline.first < 0 || d->timeline.step <= 0) { d->fail(Error::Timing); break; }
                if (!d->expected.isEmpty() && digest != d->expected) { d->fail(Error::Digest); break; }
                d->digest = digest; d->firstUtc = d->timeline.first;
                d->lastSource = d->timeline.last-d->timeline.first;
                d->duration = d->lastSource+d->timeline.step;
                if (!d->file.seek(0) || !d->clock.play()) { d->fail(Error::Clock); break; }
                d->rewindTimeline(); d->boundary = true; d->state = State::Playing; break;
            }
            // A seek starts in the middle of a stream. Full-pass digest resumes after its next EOF.
            if (d->wholePass && digest != d->digest) { d->fail(Error::Changed); break; }
            if (elapsed-d->loopBase < d->duration) { turn.waitMs = d->duration-(elapsed-d->loopBase); break; }
            if (!turn.observations.isEmpty()) { turn.budgetExpired = true; break; }
            if (d->loop == std::numeric_limits<quint64>::max()
                    || d->loopBase > std::numeric_limits<qint64>::max()-d->duration || !d->nextEpoch()) {
                d->fail(Error::Clock); break;
            }
            if (!d->file.seek(0)) { d->fail(Error::Read); break; }
            d->loopBase += d->duration; ++d->loop;
            d->rewindTimeline(); d->wholePass = true; d->boundary = true;
            d->boundaryKind = Observation::Kind::LoopBoundary; break;
        }
        const qint64 offset = d->file.pos();
        const quint64 ordinal = d->timeline.count;
        const QByteArray line = d->file.readLine(257);
        ++turn.recordsRead; turn.bytesRead += line.size();
        if (line.isEmpty() || d->file.error() != QFileDevice::NoError) { d->fail(Error::Read); break; }
        if (!d->stable()) { d->fail(Error::Changed); break; }
        Observation record;
        const Error error = RawDemoRecord::inspect(line,d->timeline,d->limits.maxGpsGapMs,record);
        if (error != Error::None) { d->fail(error); break; }
        if (d->timeline.count > d->limits.maxRecords) { d->fail(Error::Size); break; }
        d->hash.addData(line);
        if (d->state == State::Validating) { if (!d->addCheckpoint(record,offset,ordinal)) break; }
        else { d->pending = record; d->hasPending = true; }
    }
    if (d->state == State::Failed) turn.observations.clear();
    return turn;
}

bool RawDemoPlayer::beginSeek(Direction direction) {
    if (!d->worker() || d->cancel.load() || (direction != Direction::Forward && direction != Direction::Backward)
            || (d->state != State::Playing && d->state != State::Seeking) || d->finishing) return false;
    if (d->state == State::Seeking && direction == d->direction) return false;
    const qint64 real = d->clock.elapsedMs();
    const qint64 position = d->state == State::Seeking ? d->seekAt(real) : d->elapsedAt(real)-d->loopBase;
    if (position < 0) return d->fail(Error::Clock);
    if (!d->nextEpoch()) return false;
    d->seekBase = qBound(qint64(0),position,d->lastSource); d->desired = d->seekBase;
    d->seekAnchor = d->lastReal = real; d->direction = direction; d->state = State::Seeking;
    d->hasPending = d->boundary = d->scanning = false; d->seekOutput.clear();
    d->outputIndex = 0; d->scannedTarget = -1; return true;
}
bool RawDemoPlayer::updateSeek() {
    if (!d->worker() || d->state != State::Seeking || d->finishing || d->cancel.load()) return false;
    const qint64 real = d->clock.elapsedMs(), target = d->seekAt(real);
    if (target < 0) return d->fail(Error::Clock);
    d->desired = target; d->lastReal = real; return true;
}
bool RawDemoPlayer::endSeek() {
    if (!d->worker() || d->state != State::Seeking || d->finishing || d->cancel.load()) return false;
    if (!updateSeek() || !d->nextEpoch()) return false;
    d->finishing = true; d->scanning = false; d->scannedTarget = -1;
    d->seekOutput.clear(); d->outputIndex = 0; return true;
}
void RawDemoPlayer::stop() {
    if (QThread::currentThread() != d->owner) return;
    d->file.close(); d->clock.stop(); d->cancel.store(false);
    d->state = State::Stopped; d->error = Error::None;
    d->duration = d->held = d->anchor = d->loopBase = d->lastReal = d->lastSource = 0;
    d->firstUtc = -1; d->loop = 0; d->boundary = d->scanning = d->finishing = false;
    d->digest.clear(); d->expected.clear(); d->checkpoints.clear(); d->checkpoints.squeeze(); d->seekOutput.clear();
    d->seekBase = d->seekAnchor = d->desired = d->resolved = 0; d->scannedTarget = -1;
    d->wholePass = true; d->boundaryKind = Observation::Kind::LoopBoundary; d->rewindTimeline();
}
void RawDemoPlayer::requestStop() { d->cancel.store(true); }
RawDemoPlayer::State RawDemoPlayer::state() const { return d->state; }
RawDemoPlayer::Error RawDemoPlayer::error() const { return d->error; }
int RawDemoPlayer::speed() const { return d->state == State::Seeking ? int(SeekRate) : 1; }
RawDemoPlayer::Context RawDemoPlayer::context() const {
    Context c; c.activation = d->activation; c.loop = d->loop; c.epoch = d->epoch;
    c.mode = d->state == State::Seeking ? Mode::Seek : Mode::Play;
    c.valid = !d->cancel.load() && (d->state == State::Playing || d->state == State::Seeking); return c;
}
bool RawDemoPlayer::releasePending() const { return d->state == State::Seeking && d->finishing; }
quint64 RawDemoPlayer::activation() const { return d->activation; }
quint64 RawDemoPlayer::loop() const { return d->loop; }
qint64 RawDemoPlayer::currentSourcePosition() const {
    if (d->state == State::Seeking) return d->seekAt(d->clock.elapsedMs());
    if (d->state != State::Playing) return 0;
    const qint64 elapsed = d->elapsedAt(d->clock.elapsedMs());
    return elapsed < 0 ? -1 : elapsed-d->loopBase;
}
qint64 RawDemoPlayer::positionMs() const { return currentSourcePosition(); }
qint64 RawDemoPlayer::durationMs() const { return d->duration; }
qint64 RawDemoPlayer::sourceDuration() const { return d->duration; }
qint64 RawDemoPlayer::resolvedPositionMs() const { return d->resolved; }
const QVector<RawDemoPlayer::Checkpoint> &RawDemoPlayer::seekIndex() const { return d->checkpoints; }
qint64 RawDemoPlayer::indexMemoryBytes() const { return qint64(d->checkpoints.capacity())*sizeof(Checkpoint); }
QByteArray RawDemoPlayer::sha256() const { return d->digest; }
