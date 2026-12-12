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

void FanetPlusCraft::setAddress(int addressType, quint32 address)
{
    mAddressType = addressType;
    mAddress = address & 0xFFFFFF;
    mFlarmId = QString("%1").arg(mAddress,6,16,QChar('0')).toUpper();
}

FanetPlusManager::FanetPlusManager(QObject *parent) : QObject(parent)
{

}

int FanetPlusManager::searchAircraft(const FanetPlusCraft &craft) const
{
    for(int i=0;i<mTrackedCrafts.count();i++)
    {
        const FanetPlusCraft &known = mTrackedCrafts[i];
        // Same aircraft when the typed address matches, whichever receiver
        // heard it: ADS-L relays FLARM and FANET addresses with their type.
        if(craft.addressType() >= 0)
        {
            if(known.addressType() == craft.addressType() && known.address() == craft.address())
                return i;
        }
        else if(known.addressType() < 0 && known.flarmId() == craft.flarmId())
        {
            return i;
        }
    }
    return -1;
}

/* Forget aircraft not heard for a while, so the list does not keep growing
   with every target that ever came into range -- ADS-L random addresses make
   a fresh entry each time a sender reboots. */
void FanetPlusManager::dropStale()
{
    const QTime now = QTime::currentTime();
    for(int i=mTrackedCrafts.count()-1;i>=0;i--)
    {
        const int age = mTrackedCrafts[i].lastInfo().secsTo(now);
        // A negative age is midnight wrap-around; drop those too.
        if(age > 120 || age < 0)
            mTrackedCrafts.removeAt(i);
    }
}

QList<FanetPlusCraft> FanetPlusManager::trackedCrafts() const
{
    return mTrackedCrafts;
}

void FanetPlusManager::processName(int addressType, quint32 address, const QString &name)
{
    address &= 0xFFFFFF;
    mNames.insert(nameKey(addressType, address), name);
    for(FanetPlusCraft &known : mTrackedCrafts)
    {
        if(known.addressType() == addressType && known.address() == address)
            known.setName(name);
    }
}

void FanetPlusManager::processCraft(const FanetPlusCraft& report)
{
    FanetPlusCraft craft = report;
    if(craft.name().isEmpty() && craft.addressType() >= 0)
        craft.setName(mNames.value(nameKey(craft.addressType(), craft.address())));

    dropStale();
    int aircraftId = searchAircraft(craft);

    // Distance at which this packet was heard; only meaningful with our own fix.
    const Coord own = AircraftManager::instance().aircraft.coord();
    const bool ownFix = own.getLat().toDouble() != 0 || own.getLon().toDouble() != 0;
    const double distance = ownFix ? own.distanceSphere(craft.coord()).toMeters() : -1;

    int packets = 1;
    double maxDistance = distance;
    if(aircraftId >= 0)
    {
        const FanetPlusCraft &previous = mTrackedCrafts.at(aircraftId);
        packets = previous.packets() + 1;
        maxDistance = qMax(previous.maxDistance(), distance);
    }
    craft.setStats(packets, maxDistance);
    craft.setLastInfo(QTime::currentTime());

    if(aircraftId<0)
        mTrackedCrafts.append(craft);
    else
        mTrackedCrafts[aircraftId] = craft;     // the newest report wins
}
