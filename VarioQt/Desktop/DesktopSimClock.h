#ifndef DESKTOPSIMCLOCK_H
#define DESKTOPSIMCLOCK_H
#if !defined(VARIOQT_DESKTOP) || defined(__arm__) || defined(__aarch64__)
#error DesktopSimClock requires the native Desktop build
#endif

#include <QDateTime>
#include <QElapsedTimer>
#include <QObject>

class DesktopSimClock : public QObject {
    Q_OBJECT
public:
    static DesktopSimClock &instance();

    bool isActive() const { return mActive; }
    bool isPaused() const { return mPaused; }
    double speed() const { return mSpeed; }
    double effectiveSpeed() const { return mEffectiveSpeed; }

    qint64 elapsedMs() const { return mElapsedMs; }
    qint64 recordingElapsedMs() const { return mRecordingElapsedMs; }
    qint64 totalDurationMs() const { return mTotalDurationMs; }

    QDateTime currentDateTimeUtc() const { return mUtcDateTime; }
    QTime currentUtcTime() const { return mUtcDateTime.isValid() ? mUtcDateTime.time() : QTime(); }
    QTime currentLocalTime() const { return mUtcDateTime.isValid() ? mUtcDateTime.toLocalTime().time() : QTime(); }

    void activate(const QDateTime &utcDateTime, qint64 recordingElapsedMs, qint64 totalDurationMs);
    void syncFromSource(const QDateTime &utcDateTime, qint64 recordingElapsedMs, qint64 stepDeltaMs);
    void setTotalDurationMs(qint64 totalMs);
    void setPaused(bool paused);
    void setSpeed(double speed);
    void reset();

signals:
    void advanced(qint64 stepDeltaMs);

private:
    explicit DesktopSimClock(QObject *parent = nullptr);

    bool mActive = false;
    bool mPaused = true;
    double mSpeed = 1.0;
    double mEffectiveSpeed = 0.0;
    qint64 mElapsedMs = 0;
    qint64 mRecordingElapsedMs = 0;
    qint64 mTotalDurationMs = 0;
    QDateTime mUtcDateTime;

    QElapsedTimer mRateTimer;
    qint64 mRateSimAccumMs = 0;
};

#endif // DESKTOPSIMCLOCK_H
