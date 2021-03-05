#include "FanetPlusBinaryParser.h"
#include <QDebug>

FanetPlusBinaryParser::FanetPlusBinaryParser(QString msg)
{
    bool ok = true;
    for(int i=0;i<msg.length() && ok;i+=2)
    {
        mBuf[i/2] = msg.mid(i,2).toInt(&ok,16);
    }
}

bool FanetPlusBinaryParser::parseTrackingMessage(FanetPlusCraft *craft)
{
    Coord coord = payloadToCoordAbsolute(&mBuf[0]);
    Height height = payloadToHeight(&mBuf[6]);
    Angle heading = payloadToCourse(&mBuf[10]);
    craft->setCoord(coord);
    craft->setMslHeight(height);
    craft->setCourse(heading);
    return true;
}

Coord FanetPlusBinaryParser::payloadToCoordAbsolute(unsigned char* buf)
{
    if(buf == nullptr)
        return Coord();

    // Integer values
    unsigned int lati = ((unsigned int)buf[2] << 16) | (unsigned int)(buf[1] << 8) | buf[0];
    if(lati & 0x800000)
    {
        lati |= 0xFF000000;
    }
    unsigned int loni = ((unsigned int)buf[5] << 16) | ((unsigned int)buf[4] << 8) | buf[3];
    if(loni & 0x800000)
    {
        loni |= 0xFF000000;
    }
    return Coord((float)lati / 93206.0f,(float)loni / 46603.0f);
}

Height FanetPlusBinaryParser::payloadToHeight(unsigned char *buf)
{
    if(buf == nullptr)return Height(0);

    unsigned height = (unsigned int)((buf[1] & 0b00000011) << 8) | buf[0];
    if((buf[1]&0x04) != 0)height *= 4;
    return Height(height);
}

Angle FanetPlusBinaryParser::payloadToCourse(unsigned char *buf)
{
    if(buf == nullptr)return Angle(0);
    float degrees = buf[0];
    degrees *= 360.0f / 256.0f;
    return Angle::fromDegrees(degrees);
}
