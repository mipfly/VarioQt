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

QString UserData::competitionClass()
{
    return QSettings().value("UserData/CompetitionClass","Comp. Class").toString();
}

QString UserData::competitionId()
{
    return QSettings().value("UserData/CompetitionId","Comp. ID").toString();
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

void UserData::setCompetitionId(QString compId)
{
    QSettings().setValue("UserData/CompetitionId",compId);
}

void UserData::setCompetitionClass(QString compClass)
{
    QSettings().setValue("UserData/CompetitionClass",compClass);
}
