#include "Wind.h"

#include <QDebug>

#include "Utils/circRegression/circle.h"

Wind::Wind(QObject *parent) : QObject(parent)
{

}

void Wind::push(Speed flightSpeed,Angle flightCourse)
{
    float rad = flightCourse.toRadians();

    float speed = flightSpeed.toKilometersPerHour();

    pushWindXY(speed * cos(rad),speed * sin(rad));
    if(mProcessPostscale--<0)
    {
        process();
        mProcessPostscale = 25;
    }
}

void Wind::resetWindSpeed()
{
    mWindSpeedX = 0;
    mWindSpeedY = 0;
    mAvailable = false; // Both components were discarded, not a valid calm fit.
}

float Wind::dataSpreed() const
{
    return mDataSpreed;
}

float Wind::rmsError() const
{
    return mRmsError;
}

int Wind::numAverage() const
{
    return mNumAverage;
}

void Wind::setNumAverage(int num) {
    if(num == 0)
        mNumAverage = 1;
    else
        mNumAverage = num;
    resetWindSpeed();
}

void Wind::setDataSpread(int spread) {
    mDataSpreed = spread;
    resetWindSpeed();
}

void Wind::setNumReadings(int num) {
    mSpeedData.setNum(num);
    mBufPos = mFreshReadings = 0; // New history storage cannot retain old indices.
    resetWindSpeed();
}

int Wind::numReadings()
{
   return mSpeedData.num();
}

void Wind::setRmsError(float num) {
    mRmsError = num;
    resetWindSpeed();
}

void Wind::pushWindXY(qreal speedX,qreal speedY)
{
    mSpeedData.X[mBufPos] = speedX;
    mSpeedData.Y[mBufPos] = speedY;
    if (mFreshReadings < mSpeedData.n) ++mFreshReadings;
    mBufPos++;
    if(mBufPos >= mSpeedData.n)mBufPos = 0;
}

float Wind::determineSpread()
{
    float minX,minY,maxX,maxY;

    minX = mSpeedData.X[0];
    maxX = mSpeedData.X[0];
    minY = mSpeedData.Y[0];
    maxY = mSpeedData.Y[0];

    for(int i=1; i<mSpeedData.n; i++) {
        if(mSpeedData.X[i]<minX)minX = mSpeedData.X[i];
        else if(mSpeedData.X[i]>maxX)maxX = mSpeedData.X[i];

        if(mSpeedData.Y[i]<minY)minY = mSpeedData.Y[i];
        else if(mSpeedData.Y[i]>maxY)maxY = mSpeedData.Y[i];
    }

    float difX = fabs(maxX - minX);
    float difY = fabs(maxY - minY);

    return difX + difY;
}

bool Wind::dataSetValidAfterWindCompute(float x, float y,float speed)
{
    //this function is broken
    Q_UNUSED( speed )
    int totalDeviation = 0;

    for(int i=0;i<=mSpeedData.n;i++)
    {
        //place each point in a certain quadrant
        int speedX = mSpeedData.X[i] - x;
        int speedY = mSpeedData.Y[i] - y;
        totalDeviation += speedX*speedX+speedY*speedY;
    }

    qDebug()<<"sqrt(totalDeviation)"<<sqrt(totalDeviation);

    if(sqrt(totalDeviation)<mRmsError)
        return true;
    return false;
}

int Wind::process()
{
    if (mRequireFreshHistory && mFreshReadings < mSpeedData.n) return -1;
    Circle circleIni(0,0,40);
    Circle circle(0,0,0);
    reals LambdaIni=0.01;

    float spreed = determineSpread();

    //qDebug()<<"spreed="<<spreed;

    if(spreed<(mDataSpreed)) {
        //we should consider at least a spreed of x degrees
        return -1;
    }

    int code = CircleFitByLevenbergMarquardtReduced (mSpeedData,circleIni,LambdaIni,circle);
    //qDebug()<<"RMS:"<<circle.s;
    if(code == 0 && circle.r < 70 && circle.r > 25 && circle.s < mRmsError) {
        mWindSpeedX = (circle.a + mWindSpeedX*(mNumAverage-1))/mNumAverage;
        mWindSpeedY = (circle.b + mWindSpeedY*(mNumAverage-1))/mNumAverage;

        if(!qIsFinite(mWindSpeedX))mWindSpeedX = 0;
        if(!qIsFinite(mWindSpeedY))mWindSpeedY = 0;
        Angle dir = windDir();
        Speed speed = windSpeed();

        mAvailable = true;
        emit windDirComputeFinish(dir);
        emit windSpeedComputeFinish(speed);
    }
    //circle.print();
    return 0;
}

Angle Wind::windDir()
{
    float windDir = atan2(-mWindSpeedY,-mWindSpeedX) * 180 / M_PI;
    if(windDir<0)windDir+=360;
    return Angle::fromDegrees(windDir);
}

Speed Wind::windSpeed()
{
    return Speed(sqrt(mWindSpeedX*mWindSpeedX+mWindSpeedY*mWindSpeedY)/3.6);
}

void Wind::resetSourceState()
{
    for (int i = 0; i < mSpeedData.n; ++i) mSpeedData.X[i] = mSpeedData.Y[i] = 0;
    mSpeedData.meanX = mSpeedData.meanY = 0;
    mBufPos = mFreshReadings = 0; mProcessPostscale = 25;
    mWindSpeedX = mWindSpeedY = 0; mAvailable = false;
    mRequireFreshHistory = true;
}
