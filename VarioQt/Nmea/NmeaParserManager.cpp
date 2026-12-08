#include "NmeaParserManager.h"
#include "Application/Version.h"
#include "LiveFlightDataAdapter.h"

NmeaParserManager::NmeaParserManager(QObject *parent) : QObject(parent)
{
    FlightDataRouter &router = FlightDataRouter::instance();
    connectLiveFlightData(parser, router);
    router.registerResetParticipant("parser-validity", this, [this, &router](FlightDataRouter::Token token) {
        parser.resetFlightValidity(); mGpsSignalGood = false; mGpsDataGood = false; mGpsHdop = 0;
        router.acknowledgeReset("parser-validity", token);
    });
    connect(&router, &FlightDataRouter::liveGpsReceiptReceived,
            this, &NmeaParserManager::fixDataGoodReceived, Qt::DirectConnection);
    connect(&router,&FlightDataRouter::fixSignalGood,this,&NmeaParserManager::fixSignalGoodReceived, Qt::DirectConnection);
    connect(&router,&FlightDataRouter::fixHdopReceived,this,&NmeaParserManager::fixHdopReceived, Qt::DirectConnection);

    connect(&parser, &NmeaParser::receiverDataLost, this, [this] {
        mGpsDataGood = false; mGpsSignalGood = false;
    }, Qt::DirectConnection);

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
