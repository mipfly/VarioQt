#include "IgcHeader.h"

#include "Application/UserData.h"

QString IgcHeader::pilotName()
{
    return UserData::name();
}

QString IgcHeader::glider()
{
    return UserData::glider();
}

QString IgcHeader::gliderId()
{
    return UserData::gliderId();
}

QString IgcHeader::gpsDatum()
{
    return QString("WGS-1984");
}

QString IgcHeader::manufacturer()
{
    return QString("Techswarm");
}

QString IgcHeader::flightRecorder()
{
    return QString("MipFly One");
}

QString IgcHeader::gpsReceiverManufacturer()
{
    return QString("Ublox");
}

QString IgcHeader::gpsReceiverModel()
{
    return QString("M8N");
}

QString IgcHeader::gpsReceiverModelChannels()
{
    return QString ("72");
}

QString IgcHeader::gpsReceiverMaxAltitude()
{
    return QString ("5000");
}

QString IgcHeader::pressureSensorManufacturer()
{
    return QString("TEConnectivity");
}

QString IgcHeader::pressureSensorModel()
{
    return QString("MS5611");
}

QString IgcHeader::pressureSensorAltitude()
{
    return QString("20000");
}

QString IgcHeader::competitionId()
{
    return UserData::competitionId();
}

QString IgcHeader::competitionClass()
{
    return UserData::competitionClass();
}
