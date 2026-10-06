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

#include "FileUtils.h"
#include <QDir>
#include <QFileInfo>
#include <QProcess>

FileUtils::FileUtils()
{

}

bool FileUtils::inUse(QString filename)
{
    /* Walk every process's open descriptors ourselves. The image's lsof is
       busybox's, which ignores its argument and lists every open file on the
       system, so shelling out to it reported every file as busy. */
    const QString target = QFileInfo(filename).absoluteFilePath();
    const QDir proc("/proc");
    const QStringList pids = proc.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &pid : pids) {
        if (pid.isEmpty() || !pid.at(0).isDigit())
            continue;
        const QDir fds("/proc/" + pid + "/fd");
        const QFileInfoList links = fds.entryInfoList(QDir::Files | QDir::System | QDir::NoDotAndDotDot);
        for (const QFileInfo &link : links) {
            if (link.symLinkTarget() == target)
                return true;
        }
    }
    return false;
}

void FileUtils::remove(QString filename)
{
    filename = filename.replace(" ","\\ ");
    QString cmd = "rm -r "+filename;
    system(qPrintable(cmd));
}

void FileUtils::move(QString filename, QString destPath)
{
    filename = filename.replace(" ","\\ ");
    QString cmd = "mv "+filename+" "+destPath;
    system(qPrintable(cmd));
}
