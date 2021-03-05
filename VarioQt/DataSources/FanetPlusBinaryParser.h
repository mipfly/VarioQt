#ifndef FANETPLUSBINARYPARSER_H
#define FANETPLUSBINARYPARSER_H

#include <QString>
#include "DataSources/FanetPlusManager.h"

class FanetPlusBinaryParser
{
public:
    enum BinaryTypes{
        ACK = 0,
        Tracking,
        Name,
        Message,
        Service,
        Landmarks,
        RemoteConf,
        GroundTrack,
        HwInfo,
        Thermal,
        GwInfoNew
    };

    FanetPlusBinaryParser(QString msg);
public:
    bool parseTrackingMessage(FanetPlusCraft* craft);
    Coord payloadToCoordAbsolute(unsigned char *buf);
    Height payloadToHeight(unsigned char *buf);
    Angle payloadToCourse(unsigned char *buf);

private:
    unsigned char mBuf[32];
};

#endif // FANETPLUSBINARYPARSER_H
