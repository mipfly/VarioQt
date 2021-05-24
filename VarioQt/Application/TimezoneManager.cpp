/*
VarioQt
Copyright (C) 2019  SC TechSwarm SRL

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "TimezoneManager.h"

#include <string>
#include <cstdlib>
#include <iostream>
#include <QProcess>

QStringList TimezoneManager::Sregions = QStringList();
QStringList TimezoneManager::Ssubregions = QStringList();
QString TimezoneManager::SregionName = QString();


TimezoneManager::TimezoneManager()
{

}

int TimezoneManager::getTimezone() const {
    return timezone;
}

QStringList TimezoneManager::getRegions()
{
    if(Sregions.count()!=0)return Sregions;
    QProcess process;
    process.start("timedatectl list-timezones");
    process.waitForFinished(-1); // will wait forever until finished

    QString stdout = process.readAllStandardOutput();

    QStringList tokens = stdout.split("\n");
    foreach (QString token, tokens) {
        token = token.split("/").at(0);
        if(token == "")continue;
        if(Sregions.count()==0)
        {
            Sregions.append(token);
        }
        if(token != Sregions.last())
        {
            Sregions.append(token);
        }
    }
    return Sregions;
}

QStringList TimezoneManager::getSubRegions(QString region)
{
    if(region == SregionName)return Ssubregions;
    QProcess process;
    process.start("timedatectl list-timezones");
    process.waitForFinished(-1); // will wait forever until finished

    QString stdout = process.readAllStandardOutput();

    QStringList tokens = stdout.split("\n");
    QStringList res;
    foreach (QString token, tokens) {
        if(token.contains(region))
            res.append(token);
    }
    Ssubregions = res;
    SregionName = region;
    return res;
}

QString TimezoneManager::getRegion(int id)
{
    if(Sregions.count()!=0)return Sregions[id];
    QProcess process;
    process.start("timedatectl list-timezones");
    process.waitForFinished(-1); // will wait forever until finished

    QString stdout = process.readAllStandardOutput();

    QStringList tokens = stdout.split("\n");
    foreach (QString token, tokens) {
        token = token.split("/").at(0);
        if(token == "")continue;
        if(Sregions.count()==0)
        {
            Sregions.append(token);
        }
        if(token != Sregions.last())
        {
            Sregions.append(token);
        }
    }
    return Sregions[id];
}

QString TimezoneManager::getSubRegion(QString region, int id)
{
    if(region == SregionName)return Ssubregions[id];
    QProcess process;
    process.start("timedatectl list-timezones");
    process.waitForFinished(-1); // will wait forever until finished

    QString stdout = process.readAllStandardOutput();

    QStringList tokens = stdout.split("\n");
    QStringList res;
    foreach (QString token, tokens) {
        if(token.contains(region))
            res.append(token);
    }
    Ssubregions = res;
    SregionName = region;
    return res[id];
}

int TimezoneManager::getRegionCount()
{
    if(Sregions.count()!=0)return Sregions.count();
    QProcess process;
    process.start("timedatectl list-timezones");
    process.waitForFinished(-1); // will wait forever until finished

    QString stdout = process.readAllStandardOutput();

    QStringList tokens = stdout.split("\n");
    foreach (QString token, tokens) {
        token = token.split("/").at(0);
        if(token == "")continue;
        if(Sregions.count()==0)
        {
            Sregions.append(token);
        }
        if(token != Sregions.last())
        {
            Sregions.append(token);
        }
    }
    return Sregions.count();
}

int TimezoneManager::getSubRegionCount(QString region)
{
    if(region == SregionName)return Ssubregions.count();
    QProcess process;
    process.start("timedatectl list-timezones");
    process.waitForFinished(-1); // will wait forever until finished

    QString stdout = process.readAllStandardOutput();

    QStringList tokens = stdout.split("\n");
    QStringList res;
    foreach (QString token, tokens) {
        if(token.contains(region))
            res.append(token);
    }
    Ssubregions = res;
    SregionName = region;
    return res.count();
}

void TimezoneManager::setTimezone(QString tzName)
{
    VarioQSettings settings;
    settings.setValue("TimezoneManager/TimezoneName",tzName);
    setSystemTimezone(tzName);
}

void TimezoneManager::setTiemzone()
{
#ifdef __ARMEL__
    VarioQSettings settings;
    QString tzName = settings.value("TimezoneManager/TimezoneName","UTC").toString();
    setSystemTimezone(tzName);
#endif
}

void TimezoneManager::setSystemTimezone(QString tzName)
{
    QProcess process;
    QStringList arguments;
    arguments << "set-timezone"<<tzName;
    process.start("timedatectl",arguments);
    process.waitForFinished(-1); // will wait forever until finished
}
