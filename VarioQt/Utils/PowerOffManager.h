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

#ifndef POWEROFFMANAGER_H
#define POWEROFFMANAGER_H
#include <QObject>

class PowerOffManager : public QObject
{
    Q_OBJECT
public:
    enum class Intent { None, Exit, PowerOff, Reboot, MassStorage };
    static PowerOffManager &instance();
    // UI-thread only. A rejected request must not display a success message.
    bool canRequest() const;
    Intent intent() const { return mIntent; }
    bool exitProgram();
    bool powerOff();
    bool reboot();
    bool massStorageActivate();

private:
    PowerOffManager();
    bool request(Intent intent);
    Intent mIntent = Intent::None;
    void releaseHardware();

private slots:
    void doExitProgram();
    void doPowerOff();
    void doReboot();
    void doMassStorageActivate();
};

#endif // POWEROFFMANAGER_H
