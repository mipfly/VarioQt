#include "FanetPlusManager.h"
#include "Avionics/AircraftManager.h"
#include <QDebug>

FanetPlusCraft::FanetPlusCraft()
{

}

QString FanetPlusCraft::flarmId() const
{
    return mFlarmId;
}

void FanetPlusCraft::setFlarmId(const QString &flarmId)
{
    mFlarmId = flarmId;
}

QString FanetPlusCraft::name() const
{
    return mName;
}

void FanetPlusCraft::setName(const QString &name)
{
    mName = name;
}

Coord FanetPlusCraft::coord() const
{
    return mCoord;
}

void FanetPlusCraft::setCoord(const Coord &coord)
{
    mCoord = coord;
}

Speed FanetPlusCraft::speed() const
{
    return mSpeed;
}

void FanetPlusCraft::setSpeed(const Speed &speed)
{
    mSpeed = speed;
}

Speed FanetPlusCraft::verticalSpeed() const
{
    return mVerticalSpeed;
}

void FanetPlusCraft::setVerticalSpeed(const Speed &verticalSpeed)
{
    mVerticalSpeed = verticalSpeed;
}

Angle FanetPlusCraft::course() const
{
    return mCourse;
}

void FanetPlusCraft::setCourse(const Angle &course)
{
    mCourse = course;
}

Height FanetPlusCraft::gpsHeight() const
{
    return mGpsHeight;
}

void FanetPlusCraft::setGpsHeight(const Height &gpsHeight)
{
    mGpsHeight = gpsHeight;
}

Height FanetPlusCraft::mslHeight() const
{
    return mMslHeight;
}

void FanetPlusCraft::setMslHeight(const Height &mslHeight)
{
    mMslHeight = mslHeight;
}

QTime FanetPlusCraft::lastInfo() const
{
    return mLastInfo;
}

void FanetPlusCraft::setLastInfo(const QTime &lastInfo)
{
    mLastInfo = lastInfo;
}

FanetPlusManager::FanetPlusManager(QObject *parent) : QObject(parent)
{

}

int FanetPlusManager::searchAircraftById(QString id)
{
    for(int i=0;i<mTrackedCrafts.count();i++)
    {
        if(mTrackedCrafts[i].flarmId() == id)
            return i;
    }
    return -1;
}

QList<FanetPlusCraft> FanetPlusManager::trackedCrafts() const
{
    return mTrackedCrafts;
}

void FanetPlusManager::processCraft(const FanetPlusCraft& craft)
{
    int aircraftId = searchAircraftById(craft.flarmId());
    if(aircraftId<0)
    {
        mTrackedCrafts.append(craft);
        mTrackedCrafts[mTrackedCrafts.count()-1].setLastInfo(QTime::currentTime());
    }
    else
    {
        mTrackedCrafts[aircraftId] = craft;
        mTrackedCrafts[aircraftId].setLastInfo(QTime::currentTime());
        qDebug()<<"FANET+ dist="<<QString::number(AircraftManager::instance().aircraft.coord().distanceSphere(craft.coord()).toMeters())<<" m";
    }
}
