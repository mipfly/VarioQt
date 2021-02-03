#include "NmeaParserManager.h"
#include "Application/Version.h"

NmeaParserManager::NmeaParserManager(QObject *parent) : QObject(parent)
{
    connect(&parser,&NmeaParser::fixDataGood,this,&NmeaParserManager::fixDataGoodReceived);
    connect(&parser,&NmeaParser::fixSignalGood,this,&NmeaParserManager::fixSignalGoodReceived);
    connect(&parser,&NmeaParser::fixHdopReceived,this,&NmeaParserManager::fixHdopReceived);

    connect(&parser,&NmeaParser::varioSerialNumberReceived,this,&NmeaParserManager::varioSerialNumberReceived);
    connect(&parser,&NmeaParser::varioFirmwareVersionReceived,this,&NmeaParserManager::varioFirmwareReceived);
}

float NmeaParserManager::gpsHdop() const
{
    return mGpsHdop;
}

QString NmeaParserManager::varioSerialNumber() const
{
    return mVarioSerialNumber;
}

bool NmeaParserManager::gpsDataGood() const
{
    return mGpsDataGood;
}

void NmeaParserManager::fixSignalGoodReceived(bool fix)
{
    mGpsSignalGood = fix;
}

void NmeaParserManager::fixDataGoodReceived()
{
    mGpsDataGood = true;
}

void NmeaParserManager::fixHdopReceived(float hdop)
{
    mGpsHdop = hdop;
}

void NmeaParserManager::varioFirmwareReceived(QString version)
{
    Version v;
    v.setFirmwareVersion(version);
}

void NmeaParserManager::varioSerialNumberReceived(QString serial)
{
    mVarioSerialNumber = serial;
}

bool NmeaParserManager::gpsSignalGood() const
{
    return mGpsSignalGood;
}
