#ifndef GLIDE_H
#define GLIDE_H

#include <QObject>

#include "Utils/CircularBuffer.h"
#include "UnitsUtils/Speed.h"

class Glide : public QObject
{
    Q_OBJECT
    CircularBuffer mClimbBuffer;
    CircularBuffer mSpeedBuffer;
    Speed mGndSpeed = 0;
    float mValue;
public:
    explicit Glide(QObject *parent = nullptr);
    void setAverageSeconds(int seconds);

    float value() const;

signals:
    float glideChanged(float glide);

public slots:
    void setSpeed(Speed speed);
    void setVerticalSpeed(Speed speed);
};

#endif // GLIDE_H
