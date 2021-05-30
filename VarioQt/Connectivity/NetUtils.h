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

#ifndef NETUTILS_H
#define NETUTILS_H

#include <QObject>
#include <QDebug>

class NetUtils
{
public:
    NetUtils();
    static bool internetExists();
    static void wget(QString url, QString path);
    static int uploadFile(QString url, QString path, QString usrId, QString usrKey, bool fwToXcContest);
    static void wgetNamed(QString url, QString path);
    static void forceNtpUpdate();

#ifdef __ARMEL__
    static const QString host;
#else
    static const QString host;
#endif
    static const QString hostNoHttp;
};

#endif // NETUTILS_H
