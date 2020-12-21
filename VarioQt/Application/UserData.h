#ifndef USERDATA_H
#define USERDATA_H

#include <QString>

class UserData
{
public:
    UserData();
    static QString name();
    static QString glider();
    static QString gliderId();
    static void setName(QString name);
    static void setGlider(QString glider);
    static void setGliderId(QString gliderId);
};

#endif // USERDATA_H
