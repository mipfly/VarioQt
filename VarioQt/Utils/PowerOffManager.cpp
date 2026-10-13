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
#include "Hardware/HardwareManager.h"
#include "Avionics/AircraftManager.h"
#include <QApplication>
#include <QTimer>
#include <QThread>
#ifdef __ARMEL__
#include <cstdlib>
#include <unistd.h>
#endif

PowerOffManager::PowerOffManager()
{

}

PowerOffManager &PowerOffManager::instance()
{
    static PowerOffManager manager;
    return manager;
}

bool PowerOffManager::canRequest() const
{
    return QThread::currentThread() == thread() && mIntent == Intent::None
            && !AircraftManager::instance().flying();
}

bool PowerOffManager::request(Intent intent)
{
    if (!canRequest() || intent == Intent::None) return false;
    mIntent = intent;
    // One process-lifetime intent. Qt exit still waits for application cleanup;
    // this timer does not impose a cleanup deadline or request OS shutdown.
    QTimer::singleShot(500, this, [this]() {
        switch (mIntent) {
        case Intent::Exit: doExitProgram(); break;
        case Intent::PowerOff: doPowerOff(); break;
        case Intent::Reboot: doReboot(); break;
        case Intent::MassStorage: doMassStorageActivate(); break;
        case Intent::None: break;
        }
    });
    return true;
}

bool PowerOffManager::exitProgram() { return request(Intent::Exit); }
bool PowerOffManager::powerOff() { return request(Intent::PowerOff); }
bool PowerOffManager::reboot() { return request(Intent::Reboot); }
bool PowerOffManager::massStorageActivate() { return request(Intent::MassStorage); }

void PowerOffManager::doExitProgram()
{
    QApplication::quit();
}

/* Stop driving every pin before handing control back to the init script.

   The script powers the instrument down after this process exits, and the rail
   is actually switched by a microcontroller watching lines the SoC drives. A pin
   left asserted is read as the system still being busy, so the shutdown request
   is ignored and the device stays on with no way back except pulling the
   battery. Releasing a gpiod line is not enough on its own: the pad keeps its
   direction and level, so the pins have to be handed back as inputs. */
void PowerOffManager::releaseHardware()
{
#ifdef __ARMEL__
    HardwareManager::instance().releaseAllGpio();
#endif
}

void PowerOffManager::doPowerOff()
{
    releaseHardware();
    QApplication::exit(10);
}

void PowerOffManager::doReboot()
{
    releaseHardware();
    QApplication::exit(11);
}

void PowerOffManager::doMassStorageActivate()
{
    /* The data partition is NTFS, and the PC is about to read it over USB mass
       storage. ntfs3 maps the Unix "other" permission bits onto the Windows
       "Everyone" ACE, so any file created without them shows up locked on the
       PC — the default umask makes app and logger output 0600, and core dumps
       are always 0600. Grant Everyone access across the partition now, while it
       is still mounted here, so nothing is inaccessible once Windows takes over.
       (-R sets the descriptor per entry; it is O(file count), not O(size), so
       the large map files cost nothing.) */
#ifdef __ARMEL__
    system("chmod -R a+rwX /mnt/mipfly");
    sync();
#endif
    QApplication::exit(140);
}
