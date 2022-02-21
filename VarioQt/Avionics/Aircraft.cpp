#include "Aircraft.h"

#include <QDebug>

Aircraft::Aircraft(QObject *parent) : QObject(parent)
{

}

Coord Aircraft::coord() const
{
    return mCoord;
}

void Aircraft::setCoord(const Coord &coord)
{
    mCoord = coord;
    emit coordChanged(mCoord);
}

Speed Aircraft::speed() const
{
    return mSpeed;
}

void Aircraft::setSpeed(const Speed &speed)
{
    mSpeed = speed;
    emit speedChanged(mSpeed);
}

Angle Aircraft::course() const
{
    return mCourse;
}

void Aircraft::setCourse(const Angle &course)
{
    mCourse = course;
    emit courseChanged(mCourse);
}

Height Aircraft::gpsHeight() const
{
    return mGpsHeight;
}

void Aircraft::setGpsHeight(const Height &gpsHeight)
{
    mGpsHeight = gpsHeight;
    if(mMaxGpsHeight < mGpsHeight)mMaxGpsHeight = mGpsHeight;
    emit gpsHeightChanged(mGpsHeight);
}

Height Aircraft::mslHeight() const
{
    return mMslHeight;
}

void Aircraft::setMslHeight(const Height &mslHeight)
{
    mMslHeight = mslHeight;
    emit mslHeightChanged(mMslHeight);
}

Speed Aircraft::verticalSpeed() const
{
    return mVerticalSpeed;
}

Coord Aircraft::takeoffCoord() const
{
    return mTakeoffCoord;
}

QTime Aircraft::takeoffTime() const
{
    return mTakeoffTime;
}

QTime Aircraft::landTime() const
{
    return mLandTime;
}

Height Aircraft::takeoffHeight() const
{
    return mTakeoffHeight;
}

Height Aircraft::maxGpsHeight() const
{
    return mMaxGpsHeight;
}

void Aircraft::setVerticalSpeed(const Speed &verticalSpeed)
{
    //qDebug()<<"vhVar="<<airSpeed.vhVar()<<"\tVspped="<<mVerticalSpeed.value() * 100;
    mVerticalSpeed = verticalSpeed - Speed(airSpeed.vhVar()/100.0);
    //mVerticalSpeed = verticalSpeed;
    emit verticalSpeedChanged(mVerticalSpeed);
    int cmps = static_cast<int>(mVerticalSpeed.value() * 100);
    emit cmpsChanged(cmps);
}

void Aircraft::doTakeoff()
{
    mMaxGpsHeight = mGpsHeight;
    mTakeoffCoord = mCoord;
    mTakeoffTime = QTime::currentTime();
    mTakeoffHeight = mGpsHeight;
}

void Aircraft::doLand()
{
    mLandTime = QTime::currentTime();
}
