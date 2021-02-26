#ifndef NMEAUTIL_H
#define NMEAUTIL_H

#include <QString>

class NmeaUtil
{
public:
    NmeaUtil();
    static QString addChecksum(QString msg);
};

#endif // NMEAUTIL_H
