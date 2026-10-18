#ifndef WINDMANAGER_H
#define WINDMANAGER_H

#include <QObject>

#include "Wind.h"

class WindManager : public QObject
{
    Q_OBJECT
    explicit WindManager(QObject *parent = nullptr);
    virtual ~WindManager() {}
    Wind wind;
public:
    static WindManager & instance()
    {
        static WindManager instance;
        return instance;
    }

    void setNumAverage(int avg);
    int numAverage();

    void setNumReadings(int read);
    int numReadings();

    void setRmsError(float error);
    float getRmsError();

    void setDataSpread(int spread);
    int dataSpread();

    void resetSourceState();
    bool available() const;
    Angle windDir();
    Speed windSpeed();

signals:
    void windInvalidated(); // Availability change, never a fabricated measurement.
    void windDirComputeFinish(Angle dir);
    void windSpeedComputeFinish(Speed speed);

public slots:

};

#endif // WINDMANAGER_H
