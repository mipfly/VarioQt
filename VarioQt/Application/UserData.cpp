#include "UserData.h"

#include "Application/VarioQSettings.h"

UserData::UserData()
{

}

QString UserData::name()
{
    return VarioQSettings().value("UserData/Name","Pilot Name").toString();
}

QString UserData::glider()
{
    return VarioQSettings().value("UserData/Glider","Glider").toString();
}

QString UserData::gliderId()
{
    return VarioQSettings().value("UserData/GliderId","Glider ID").toString();
}

QString UserData::competitionClass()
{
    return VarioQSettings().value("UserData/CompetitionClass","Comp. Class").toString();
}

QString UserData::competitionId()
{
    return VarioQSettings().value("UserData/CompetitionId","Comp. ID").toString();
}

void UserData::setName(QString name)
{
    VarioQSettings().setValue("UserData/Name",name);
}

void UserData::setGlider(QString glider)
{
    VarioQSettings().setValue("UserData/Glider",glider);
}

void UserData::setGliderId(QString gliderId)
{
    VarioQSettings().setValue("UserData/GliderId",gliderId);
}

void UserData::setCompetitionId(QString compId)
{
    VarioQSettings().setValue("UserData/CompetitionId",compId);
}

void UserData::setCompetitionClass(QString compClass)
{
    VarioQSettings().setValue("UserData/CompetitionClass",compClass);
}
