#ifndef TAKEOFFDETECT_H
#define TAKEOFFDETECT_H

#include <QObject>
#include <QTimer>

class TakeoffDetect : public QObject
{
    Q_OBJECT
public:
    TakeoffDetect(QObject *parent = nullptr);

    bool flying() const;

    int flightId() const;

private:
    QTimer m1SecondTimer;
    bool mFlying = false;
    int mCount = 0;
    int mFlightId = 0;

    const int mTakeoffLimit = 5;
    const int mLandLimit = 15;
    const float mVSpeedLimit = 0.7;

private slots:
    void timerTick();

signals:
    void takeoff();
    void landed();
};

#endif // TAKEOFFDETECT_H
