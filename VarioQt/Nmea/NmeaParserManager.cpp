#include "NmeaParserManager.h"

NmeaParserManager::NmeaParserManager(QObject *parent) : QObject(parent)
{
    connect(&parser,&NmeaParser::fixDataGood,this,&NmeaParserManager::fixDataGoodReceived);
    connect(&parser,&NmeaParser::fixSignalGood,this,&NmeaParserManager::fixSignalGoodReceived);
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

bool NmeaParserManager::gpsSignalGood() const
{
    return mGpsSignalGood;
}
