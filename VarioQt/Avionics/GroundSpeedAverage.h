#ifndef GROUNDSPEEDAVERAGE_H
#define GROUNDSPEEDAVERAGE_H

#include <QObject>
#include <deque>
#include "UnitsUtils/Speed.h"

class GroundSpeedAverage : public QObject
{
public:
    struct Result {
        bool valid = false;
        double metersPerSecond = 0.0;
    };

    static GroundSpeedAverage &instance();

    // Mathematical API: timestamps are nonnegative milliseconds in one domain.
    void addSample(qint64 timestampMs, Speed speed);
    Result average(qint64 windowMs, qint64 nowMs);
    void reset();
    void requestWindow(qint64 windowMs);

    // Source-facing query; callers do not select or access the active clock.
    Result average(qint64 windowMs);

private:
    explicit GroundSpeedAverage(QObject *parent = nullptr);
    void onSpeed(qint64 timestampMs, Speed speed);
    void onFixStatus(bool valid);

    struct Sample {
        qint64 timestampMs;
        double metersPerSecond;
    };
    static constexpr qint64 MaxSampleGapMs = 5000;
    qint64 mRetainedWindowMs = 30000;
    std::deque<Sample> mSamples;
    bool mHasPendingSpeed = false;
    qint64 mPendingTimestampMs = 0;
    Speed mPendingSpeed;
};

#endif // GROUNDSPEEDAVERAGE_H
