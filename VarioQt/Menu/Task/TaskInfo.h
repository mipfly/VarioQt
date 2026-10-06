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

#ifndef TASKINFO_H
#define TASKINFO_H

#include <QCoreApplication>
#include <QString>
#include <QTime>

/* Summary of the loaded task for the menu's detail box: the two distances a
   task is quoted by — shortest path and through the centres — in the pilot's
   distance unit, the earth model they were measured on, and the timing. */
class TaskInfo
{
    Q_DECLARE_TR_FUNCTIONS(TaskInfo)
public:
    static QString text();

private:
    static QString formatDistance(float km);
    static QString formatTime(const QTime &time);
};

#endif // TASKINFO_H
