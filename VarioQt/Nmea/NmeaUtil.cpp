#include "NmeaUtil.h"

NmeaUtil::NmeaUtil()
{

}

QString NmeaUtil::addChecksum(QString msg)
{
    int16_t cheksum = 0;
    QByteArray buf = msg.toUtf8();
    for(int i=1;i<msg.length();i++)
    {
        cheksum ^=  ((unsigned char)buf[i]);
    }
    msg+="*"+QString::number(cheksum,16);
    return msg;
}
