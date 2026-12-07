#include "Desktop/DesktopRawFeed.h"
#include "Avionics/FlightDataRouter.h"
#include "Avionics/FlightSourceStateReset.h"
#include "Desktop/DesktopSimClock.h"
#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QLocalSocket>
#include <algorithm>
#include <cmath>
#ifndef Q_OS_WIN
#include <sys/stat.h>
#endif

namespace {
QString rawArg(const QStringList &args, const QString &key)
{
    const int i = args.indexOf(key);
    return (i >= 0 && i + 1 < args.size()) ? args.at(i + 1) : QString();
}

bool parseRmcDateTime(const QByteArray &line, QDateTime &utcOut, QString &utcStrOut)
{
    if (!line.startsWith("$GNRMC,") && !line.startsWith("$GPRMC,")) return false;
    const QList<QByteArray> parts = line.split(',');
    if (parts.size() < 10 || parts[1].size() < 6) return false;
    const QByteArray &t = parts[1];
    utcStrOut = QString::fromLatin1(t);

    const int hh = t.mid(0, 2).toInt();
    const int mm = t.mid(2, 2).toInt();
    const double ss = t.mid(4).toDouble();
    const int wholeSec = int(std::floor(ss));
    const int msec = qBound(0, int(std::llround((ss - wholeSec) * 1000.0)), 999);
    const QTime qt(hh, mm, wholeSec, msec);
    if (!qt.isValid()) return false;

    QDate qd;
    if (parts[9].size() == 6) {
        qd = QDate::fromString(QString::fromLatin1(parts[9]), QStringLiteral("ddMMyy"));
        if (qd.isValid() && qd.year() < 2000) qd = qd.addYears(100);
    }
    if (!qd.isValid()) qd = QDate(2020, 1, 1);
    utcOut = QDateTime(qd, qt, Qt::UTC);
    return utcOut.isValid();
}
} // namespace

DesktopRawFeed &DesktopRawFeed::instance()
{
    static DesktopRawFeed feed;
    return feed;
}

DesktopRawFeed::DesktopRawFeed(QObject *parent) : QObject(parent)
{
    mTimer.setSingleShot(true);
    connect(&mServer, &QLocalServer::newConnection, this, &DesktopRawFeed::onNewConnection);
    connect(&mTimer, &QTimer::timeout, this, &DesktopRawFeed::onTick);
}

DesktopRawFeed::~DesktopRawFeed()
{
    mPlaying = false;
    mTimer.stop();
    if (mFile.isOpen()) mFile.close();
    mServer.close();
    if (!mSocketPath.isEmpty()) QFile::remove(mSocketPath);
}

bool DesktopRawFeed::buildIndex()
{
    mIndex.clear();
    mTotalDurationMs = 0;
    mStartRelMs = 0;
    mFirstUtc = QDateTime();

    QFile f(mFilePath);
    if (!f.open(QIODevice::ReadOnly)) return false;

    qint64 batchStartOffset = 0;
    qint64 batchStartLine = 0;
    qint64 lineNum = 0;
    QDateTime prevUtc;

    while (!f.atEnd()) {
        const QByteArray line = f.readLine();
        ++lineNum;
        QDateTime utc;
        QString utcStr;
        if (parseRmcDateTime(line, utc, utcStr)) {
            if (!mFirstUtc.isValid()) mFirstUtc = utc;
            if (prevUtc.isValid() && utc < prevUtc) {
                while (utc < prevUtc) utc = utc.addDays(1);
            }
            prevUtc = utc;
            const qint64 relMs = mFirstUtc.msecsTo(utc);
            RawIndexEntry entry;
            entry.byteOffset = batchStartOffset;
            entry.lineNumber = batchStartLine;
            entry.relMs = relMs;
            entry.utc = utc;
            entry.utcStr = utcStr;
            mIndex.append(entry);
            mTotalDurationMs = qMax(mTotalDurationMs, relMs);
            batchStartOffset = f.pos();
            batchStartLine = lineNum;
        }
    }

    if (mStartLine > 0 && !mIndex.isEmpty()) {
        const int idx = findIndexForLine(mStartLine);
        mStartRelMs = mIndex.at(idx).relMs;
    }
    DesktopSimClock::instance().setTotalDurationMs(mTotalDurationMs);
    return !mIndex.isEmpty();
}

int DesktopRawFeed::findIndexForMs(qint64 ms) const
{
    if (mIndex.isEmpty()) return 0;
    auto it = std::lower_bound(mIndex.begin(), mIndex.end(), ms,
                               [](const RawIndexEntry &e, qint64 target) { return e.relMs < target; });
    if (it == mIndex.end()) return mIndex.size() - 1;
    return int(it - mIndex.begin());
}

int DesktopRawFeed::findIndexForLine(qint64 line) const
{
    if (mIndex.isEmpty()) return 0;
    auto it = std::lower_bound(mIndex.begin(), mIndex.end(), line,
                               [](const RawIndexEntry &e, qint64 target) { return e.lineNumber < target; });
    if (it == mIndex.end()) return mIndex.size() - 1;
    return int(it - mIndex.begin());
}

bool DesktopRawFeed::configureFromArgs(const QStringList &args)
{
    const QString path = rawArg(args, QStringLiteral("--desktop-raw"));
    if (path.isEmpty()) return true;
    const QString canonical = QFileInfo(path).canonicalFilePath();
    if (canonical.isEmpty() || !QFileInfo(canonical).isFile()) {
        qCritical("Desktop RAW file not found");
        return false;
    }
    mFilePath = canonical;
    mStartLine = qMax<qint64>(0, rawArg(args, QStringLiteral("--desktop-raw-line")).toLongLong());

    if (!buildIndex()) {
        qCritical("Desktop RAW file contains no valid RMC records");
        return false;
    }

    const QString runtime = qEnvironmentVariable("VARIOQT_DESKTOP_RUNTIME");
    if (runtime.isEmpty()) return false;
#ifdef Q_OS_WIN
    mSocketPath = QStringLiteral("onex-sim-flight-%1").arg(QCoreApplication::applicationPid());
    mServer.setMaxPendingConnections(1);
    mServer.setSocketOptions(QLocalServer::UserAccessOption);
    if (!mServer.listen(mSocketPath)) {
        qCritical("Desktop RAW private named pipe listen failed");
        return false;
    }
    qputenv("VARIOQT_SIM_FLIGHT_SOCKET", mSocketPath.toUtf8());
#else
    const QString envSockDir = qEnvironmentVariable("VARIOQT_SIM_SOCKET_DIR");
    const QString sockDir = envSockDir.isEmpty() ? (runtime + QStringLiteral("/sim-sock")) : envSockDir;
    QDir().mkpath(sockDir);
    ::chmod(QFile::encodeName(sockDir).constData(), 0700);

    mSocketPath = sockDir + QStringLiteral("/flight.sock");
    QFile::remove(mSocketPath);
    mServer.setMaxPendingConnections(1);
    mServer.setSocketOptions(QLocalServer::UserAccessOption);
    if (!mServer.listen(mSocketPath)) {
        qCritical("Desktop RAW private socket listen failed");
        return false;
    }
    ::chmod(QFile::encodeName(mSocketPath).constData(), 0600);
    qputenv("VARIOQT_SIM_FLIGHT_SOCKET", mSocketPath.toLocal8Bit());
#endif
    mRequested = true;
    return true;
}

void DesktopRawFeed::onNewConnection()
{
    if (mClient) {
        mClient->close();
        mClient->deleteLater();
    }
    mClient = mServer.nextPendingConnection();
}

void DesktopRawFeed::resetSimulationState()
{
    DesktopSimClock::instance().reset();
    resetSynchronousFlightSourceState();
}

bool DesktopRawFeed::readNextBatch(QByteArray &batchOut, qint64 &relMsOut, QDateTime &utcOut, QString &utcStrOut)
{
    batchOut.clear();
    if (!mFile.isOpen() || mFile.atEnd()) return false;

    for (int i = 0; i < 32 && !mFile.atEnd(); ++i) {
        const QByteArray rawLine = mFile.readLine();
        ++mLineNumber;
        QByteArray trimmed = rawLine;
        while (trimmed.endsWith('\r') || trimmed.endsWith('\n')) trimmed.chop(1);
        if (trimmed.isEmpty()) continue;
        batchOut.append(trimmed);
        batchOut.append('\n');

        QDateTime utc;
        QString utcStr;
        if (parseRmcDateTime(trimmed, utc, utcStr)) {
            if (mLastParsedUtc.isValid() && utc < mLastParsedUtc) {
                while (utc < mLastParsedUtc) utc = utc.addDays(1);
            }
            mLastParsedUtc = utc;
            relMsOut = mFirstUtc.isValid() ? mFirstUtc.msecsTo(utc) : 0;
            utcOut = utc;
            utcStrOut = utcStr;
            return true;
        }
    }
    return !batchOut.isEmpty();
}

void DesktopRawFeed::start()
{
    if (!mRequested || mIndex.isEmpty()) return;
    if (!mFile.isOpen()) {
        mFile.setFileName(mFilePath);
        if (!mFile.open(QIODevice::ReadOnly)) return;
        const int idx = (mStartLine > 0) ? findIndexForLine(mStartLine) : 0;
        const auto &e = mIndex.at(idx);
        mFile.seek(e.byteOffset);
        mLineNumber = e.lineNumber;
        mCurrentRelMs = e.relMs;
        mLastParsedUtc = e.utc;
        mLastUtc = e.utcStr;
        DesktopSimClock::instance().activate(e.utc, e.relMs, mTotalDurationMs);
    } else {
        DesktopSimClock::instance().setPaused(false);
    }
    mAnchorSimMs = mCurrentRelMs;
    mAnchorHost.restart();
    mPlaying = true;
    mTimer.start(1);
}

void DesktopRawFeed::pause()
{
    mPlaying = false;
    mTimer.stop();
    DesktopSimClock::instance().setPaused(true);
}

void DesktopRawFeed::stop()
{
    mPlaying = false;
    mTimer.stop();
    if (mFile.isOpen()) mFile.close();
    mLineNumber = 0;
    mCurrentRelMs = 0;
    mLastParsedUtc = QDateTime();
    mLastUtc.clear();
    resetSimulationState();
}

void DesktopRawFeed::restart()
{
    if (!mRequested) return;
    seekToMs(0);
    if (!mPlaying) start();
}

void DesktopRawFeed::setSpeed(double speed)
{
    if (speed <= 0.0) return;
    mSpeed = speed;
    DesktopSimClock::instance().setSpeed(speed);
    if (mPlaying) {
        mAnchorSimMs = mCurrentRelMs;
        mAnchorHost.restart();
        mTimer.start(1);
    }
}

void DesktopRawFeed::seekToMs(qint64 targetMs)
{
    if (!mRequested || mIndex.isEmpty()) return;
    const bool wasPlaying = mPlaying;
    mPlaying = false;
    mTimer.stop();

    targetMs = qBound<qint64>(0, targetMs, mTotalDurationMs);
    const qint64 preRollMs = qMax<qint64>(0, targetMs - 30000);
    const int preIdx = findIndexForMs(preRollMs);
    const auto &preEntry = mIndex.at(preIdx);

    if (!mFile.isOpen()) {
        mFile.setFileName(mFilePath);
        if (!mFile.open(QIODevice::ReadOnly)) return;
    }

    resetSimulationState();

    mFile.seek(preEntry.byteOffset);
    mLineNumber = preEntry.lineNumber;
    mCurrentRelMs = preEntry.relMs;
    mLastParsedUtc = preEntry.utc;
    mLastUtc = preEntry.utcStr;

    DesktopSimClock::instance().activate(preEntry.utc, preEntry.relMs, mTotalDurationMs);
    DesktopSimClock::instance().setSpeed(mSpeed);

    // Deterministic pre-roll from preRollMs up to targetMs
    if (mClient && mClient->state() == QLocalSocket::ConnectedState) {
        qint64 prevRelMs = preEntry.relMs;
        while (!mFile.atEnd()) {
            const qint64 nextPos = mFile.pos();
            QByteArray batch;
            qint64 relMs = prevRelMs;
            QDateTime utc;
            QString utcStr;
            if (!readNextBatch(batch, relMs, utc, utcStr)) break;
            if (relMs > targetMs && nextPos > preEntry.byteOffset) {
                mFile.seek(nextPos);
                break;
            }
            const qint64 stepMs = qMax<qint64>(0, relMs - prevRelMs);
            prevRelMs = relMs;
            mCurrentRelMs = relMs;
            mLastUtc = utcStr;
            DesktopSimClock::instance().syncFromSource(utc, relMs, stepMs);
            mClient->write(batch);
            mClient->flush();
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
            if (relMs >= targetMs) break;
        }
    }

    mAnchorSimMs = mCurrentRelMs;
    mAnchorHost.restart();
    if (wasPlaying) {
        DesktopSimClock::instance().setPaused(false);
        mPlaying = true;
        mTimer.start(1);
    } else {
        DesktopSimClock::instance().setPaused(true);
    }
}

void DesktopRawFeed::onTick()
{
    if (!mPlaying || !mFile.isOpen()) return;
    if (!mClient || mClient->state() != QLocalSocket::ConnectedState) {
        mTimer.start(25);
        return;
    }
    if (mFile.atEnd()) {
        stop();
        return;
    }

    const qint64 targetSimMs = mAnchorSimMs + qint64(double(mAnchorHost.elapsed()) * mSpeed);
    const qint64 prevRelMs = mCurrentRelMs;
    qint64 stepAccumMs = 0;
    QByteArray combinedBatch;
    bool hitEof = false;

    for (int b = 0; b < 64; ++b) {
        const qint64 savedPos = mFile.pos();
        const qint64 savedLine = mLineNumber;
        const QDateTime savedUtc = mLastParsedUtc;
        QByteArray batch;
        qint64 relMs = mCurrentRelMs;
        QDateTime utc;
        QString utcStr;
        if (!readNextBatch(batch, relMs, utc, utcStr)) {
            hitEof = true;
            break;
        }
        // Always emit at least 1 batch if due; otherwise stop before future batch
        if (b > 0 && relMs > targetSimMs) {
            mFile.seek(savedPos);
            mLineNumber = savedLine;
            mLastParsedUtc = savedUtc;
            break;
        }
        combinedBatch.append(batch);
        stepAccumMs += qMax<qint64>(0, relMs - mCurrentRelMs);
        mCurrentRelMs = relMs;
        if (!utcStr.isEmpty()) mLastUtc = utcStr;
        if (relMs >= targetSimMs) break;
    }

    if (!combinedBatch.isEmpty()) {
        if (stepAccumMs > 0 || mCurrentRelMs > prevRelMs) {
            DesktopSimClock::instance().syncFromSource(mLastParsedUtc, mCurrentRelMs, stepAccumMs);
        }
        mClient->write(combinedBatch);
        mClient->flush();
    }

    if (hitEof || mFile.atEnd()) {
        stop();
        return;
    }

    const int nextIdx = findIndexForMs(mCurrentRelMs + 1);
    const qint64 nextRelMs = (nextIdx < mIndex.size()) ? mIndex.at(nextIdx).relMs : (mCurrentRelMs + 200);
    const qint64 remainingSimMs = qMax<qint64>(1, nextRelMs - targetSimMs);
    const int delayMs = qBound(1, int(std::ceil(double(remainingSimMs) / mSpeed)), 500);
    if (mPlaying) mTimer.start(delayMs);
}
