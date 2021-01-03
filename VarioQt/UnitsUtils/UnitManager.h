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

#ifndef UNITMANAGER_H
#define UNITMANAGER_H

#include <QObject>

class SystemSpeed
{
public:
    static QString prefferedUnit();
    static void setPrefferedUnit(QString unit);
    static QStringList unitList();

    SystemSpeed(float siValue);
    void setValue(float siValue);
    void setValuePrefferedFormat(float value);
    float getValuePrefferedFormat();
    QString getPrefferedFormat();
    float value();
private:
    float mValue;
};

class SystemVerticalSpeed
{
public:
    static QString prefferedUnit();
    static void setPrefferedUnit(QString unit);
    static QStringList unitList();

    SystemVerticalSpeed(float siValue);
    void setValue(float siValue);
    void setValuePrefferedFormat(float value);
    float getValuePrefferedFormat();
    QString getPrefferedFormat();
    float value();
private:
    float mValue;
};

class SystemHeight
{
public:
    static QString prefferedUnit();
    static void setPrefferedUnit(QString unit);
    static QStringList unitList();

    SystemHeight(float siValue);
    void setValue(float siValue);
    void setValuePrefferedFormat(float value);
    float getValuePrefferedFormat();
    QString getPrefferedFormat();
    float value();
private:
    float mValue;
};

class SystemDistance
{
public:
    static QString prefferedUnit();
    static void setPrefferedUnit(QString unit);
    static QStringList unitList();

    SystemDistance(float siValue);
    void setValue(float siValue);
    void setValuePrefferedFormat(float value);
    float getValuePrefferedFormat();
    QString getPrefferedFormat();
    float value();
private:
    float mValue;
};

class SystemCoord
{
public:
    enum CoordInputFormat{Decimal,DMS};
    static CoordInputFormat prefferedUnit();
    static void setPrefferedUnit(CoordInputFormat unit);
    static QStringList unitList();
};

#endif // UNITMANAGER_H
