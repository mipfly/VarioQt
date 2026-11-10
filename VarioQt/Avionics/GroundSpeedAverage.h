#ifndef GROUNDSPEEDAVERAGE_H
#define GROUNDSPEEDAVERAGE_H

#include <QObject>
#include <deque>
#include "FlightDataRouter.h"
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
    void addObservation(qint64 timeMs, Speed speed, qint64 intervalStartMs = -1);
    void bindRouter(FlightDataRouter &router);
    void setObservationTime(qint64 timeMs) { mObservationTime = timeMs; }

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
        qint64 endMs = -1;
        Sample(qint64 t, double v, qint64 end = -1) : timestampMs(t), metersPerSecond(v), endMs(end) {}
    };
    static constexpr qint64 MaxSampleGapMs = 5000;
    qint64 mRetainedWindowMs = 30000;
    std::deque<Sample> mSamples;
    QPointer<FlightDataRouter> mRouter;
    QList<QMetaObject::Connection> mConnections;
    qint64 mObservationTime = -1;
    bool mHasPendingSpeed = false;
    qint64 mPendingTimestampMs = 0;
    Speed mPendingSpeed;
};

#endif // GROUNDSPEEDAVERAGE_H
