#ifndef GLIDE_H
#define GLIDE_H

#include <QObject>
#include "TemporalAverage.h"

#include "Utils/CircularBuffer.h"
#include "UnitsUtils/Speed.h"

class Glide : public QObject
{
    Q_OBJECT
private:
    TemporalAverage mTemporalClimb, mTemporalSpeed;
    bool mTemporalActive = false;
    CircularBuffer mClimbBuffer;
    CircularBuffer mSpeedBuffer;
    Speed mGndSpeed = 0;
    float mValue = 0;
    bool mAvailable = false;
    bool mSpeedAvailable = false;
    bool mSourceWasReset = false;
public:
    explicit Glide(QObject *parent = nullptr);
    void setAverageSeconds(int seconds);

    float value() const;
    void resetSourceState();
    void pushObservation(Speed ground, Speed vertical, qint64 timeMs, qint64 intervalStartMs = -1);
    bool available() const { return mAvailable; }
    bool temporalActive() const { return mTemporalActive; }
    bool speedAvailable() const { return mSpeedAvailable; }

signals:
    float glideChanged(float glide);

public slots:
    void setSpeed(Speed speed);
    void setVerticalSpeed(Speed speed);
};

#endif // GLIDE_H
