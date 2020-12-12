#ifndef WIND_H
#define WIND_H

#include <QObject>

#include "Utils/circRegression/data.h"
#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Speed.h"

class Wind : public QObject
{
    Q_OBJECT
    int process();
    bool dataSetValidAfterWindCompute(float x, float y, float speed);
    float determineSpread();
    void resetWindSpeed();

    float mWindSpeedX = 0;
    float mWindSpeedY = 0;

    int mBufPos = 0;
    Data mSpeedData;
    int mNumAverage = 10;

    float mRmsError = 5;

    float mDataSpreed = 60;
    int mProcessPostscale = 25;
    void pushWindXY(qreal speedX, qreal speedY);
public:
    explicit Wind(QObject *parent = nullptr);

    void setNumReadings(int);
    void setNumAverage(int);
    void setDataSpread(int);
    void setRmsError(float);

    Degree windDir();
    Speed windSpeed();
    int numAverage() const;

    float rmsError() const;

    float dataSpreed() const;

    int numReadings();
signals:
    void windDirComputeFinis(Degree dir);
    void windSpeedComputeFinis(Speed speed);

public slots:
    void push(Speed flightSpeed,Degree flightHeading);
};

#endif // WIND_H
