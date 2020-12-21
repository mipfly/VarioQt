#ifndef IGCHEADER_H
#define IGCHEADER_H

#include <QString>

class IgcHeader
{
public:
    static QString pilotName();

    static QString glider();

    static QString gliderId();

    static QString gpsDatum();

    static QString manufacturer();

    static QString flightRecorder();

    static QString gpsReceiverManufacturer();

    static QString gpsReceiverModel();

    static QString pressureSensorManufacturer();

    static QString pressureSensorModel();
};

#endif // IGCHEADER_H
