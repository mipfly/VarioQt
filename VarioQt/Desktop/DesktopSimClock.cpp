#include "Desktop/DesktopSimClock.h"

DesktopSimClock &DesktopSimClock::instance()
{
    static DesktopSimClock clock;
    return clock;
}

DesktopSimClock::DesktopSimClock(QObject *parent) : QObject(parent)
{
    mRateTimer.start();
}

void DesktopSimClock::activate(const QDateTime &utcDateTime, qint64 recordingElapsedMs, qint64 totalDurationMs)
{
    mActive = true;
    mPaused = false;
    mUtcDateTime = utcDateTime;
    mRecordingElapsedMs = qMax<qint64>(0, recordingElapsedMs);
    mTotalDurationMs = qMax<qint64>(0, totalDurationMs);
    mElapsedMs = 0;
    mRateSimAccumMs = 0;
    mEffectiveSpeed = mSpeed;
    mRateTimer.restart();
}

void DesktopSimClock::syncFromSource(const QDateTime &utcDateTime, qint64 recordingElapsedMs, qint64 stepDeltaMs)
{
    if (!mActive) {
        activate(utcDateTime, recordingElapsedMs, mTotalDurationMs);
        return;
    }
    if (utcDateTime.isValid())
        mUtcDateTime = utcDateTime;
    if (recordingElapsedMs >= 0)
        mRecordingElapsedMs = recordingElapsedMs;
    if (stepDeltaMs > 0) {
        mElapsedMs += stepDeltaMs;
        mRateSimAccumMs += stepDeltaMs;
        const qint64 hostMs = mRateTimer.elapsed();
        if (hostMs >= 800) {
            mEffectiveSpeed = double(mRateSimAccumMs) / double(hostMs);
            mRateSimAccumMs = 0;
            mRateTimer.restart();
        }
        emit advanced(stepDeltaMs);
    }
}

void DesktopSimClock::setTotalDurationMs(qint64 totalMs)
{
    mTotalDurationMs = qMax<qint64>(0, totalMs);
}

void DesktopSimClock::setPaused(bool paused)
{
    mPaused = paused;
    if (paused) {
        mEffectiveSpeed = 0.0;
        mRateSimAccumMs = 0;
    } else {
        mRateSimAccumMs = 0;
        mRateTimer.restart();
    }
}

void DesktopSimClock::setSpeed(double speed)
{
    if (speed <= 0.0) return;
    mSpeed = speed;
    mRateSimAccumMs = 0;
    mRateTimer.restart();
}

void DesktopSimClock::reset()
{
    mActive = false;
    mPaused = true;
    mElapsedMs = 0;
    mRecordingElapsedMs = 0;
    mEffectiveSpeed = 0.0;
    mRateSimAccumMs = 0;
    mUtcDateTime = QDateTime();
}
