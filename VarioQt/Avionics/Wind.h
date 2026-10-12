#ifndef WIND_H
#define WIND_H

#include <QObject>

#include "Utils/circRegression/data.h"
#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Speed.h"

class Wind : public QObject
{
    Q_OBJECT
private:
    int process();
    bool dataSetValidAfterWindCompute(float x, float y, float speed);
    float determineSpread();
    void resetWindSpeed();

    float mWindSpeedX = 0;
    float mWindSpeedY = 0;

    int mBufPos = 0;
    int mFreshReadings = 0;
    bool mRequireFreshHistory = false;
    bool mAvailable = false;
    Data mSpeedData;
    int mNumAverage = 10;

    float mRmsError = 5;

    float mDataSpreed = 60;
    int mProcessPostscale = 25;
    void pushWindXY(qreal speedX, qreal speedY);
public:
    explicit Wind(QObject *parent = nullptr);
    void resetSourceState();
    bool available() const { return mAvailable; }

    void setNumReadings(int);
    void setNumAverage(int);
    void setDataSpread(int);
    void setRmsError(float);

    Angle windDir();
    Speed windSpeed();
    int numAverage() const;

    float rmsError() const;

    float dataSpreed() const;

    int numReadings();
signals:
    void windDirComputeFinish(Angle dir);
    void windSpeedComputeFinish(Speed speed);

public slots:
    void push(Speed flightSpeed, Angle flightCourse);
};

#endif // WIND_H
