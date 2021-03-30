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

#include "PowerOffManager.h"
#include <QApplication>
#include <QTimer>

PowerOffManager::PowerOffManager()
{

}

void PowerOffManager::exitProgram()
{
    QTimer::singleShot(500, this, SLOT(doExitProgram()));
}

void PowerOffManager::powerOff()
{
    QTimer::singleShot(500, this, SLOT(doPowerOff()));
}

void PowerOffManager::reboot()
{
    QTimer::singleShot(500, this, SLOT(doReboot()));
}

void PowerOffManager::massStorageActivate()
{
    QTimer::singleShot(500, this, SLOT(doMassStorageActivate()));
}

void PowerOffManager::doExitProgram()
{
    QApplication::quit();
}

void PowerOffManager::doPowerOff()
{
    QApplication::exit(10);
}

void PowerOffManager::doReboot()
{
    QApplication::exit(11);
}

void PowerOffManager::doMassStorageActivate()
{
    QApplication::exit(140);
}
