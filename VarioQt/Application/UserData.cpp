#include "UserData.h"

#include <QSettings>

UserData::UserData()
{

}

QString UserData::name()
{
    return QSettings().value("UserData/Name","Pilot Name").toString();
}

QString UserData::glider()
{
    return QSettings().value("UserData/Glider","Glider").toString();
}

QString UserData::gliderId()
{
    return QSettings().value("UserData/GliderId","Glider ID").toString();
}

void UserData::setName(QString name)
{
    QSettings().setValue("UserData/Name",name);
}

void UserData::setGlider(QString glider)
{
    QSettings().setValue("UserData/Glider",glider);
}

void UserData::setGliderId(QString gliderId)
{
    QSettings().setValue("UserData/GliderId",gliderId);
}
