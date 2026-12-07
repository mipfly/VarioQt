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

#include "BTUtil.h"
#include "QProcess"
#include <QDebug>
#include <QThread>
#include <qbluetoothaddress.h>
#include <qbluetoothdevicediscoveryagent.h>
#include <qbluetoothlocaldevice.h>
#ifndef VARIOQT_DESKTOP
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDBusVariant>
#endif

BTUtil::BTUtil()
{

}

bool BTUtil::hciDeviceIsAvailable()
{
#ifdef VARIOQT_DESKTOP
    return false; // Keeps RFCOMM/BLE factories from activating host adapters.
#else
    QProcess pingProcess;
    QString exe = "hcitool dev";
    pingProcess.start(exe);
    pingProcess.waitForFinished();
    QString output(pingProcess.readAll());
    if (output.length()<10)return false;
    return true;
#endif
}

void BTUtil::removeBTEntry(QString address)
{
#ifdef VARIOQT_DESKTOP
    Q_UNUSED(address);
#else
    QString command = "echo \"remove ";
    command += address;
    command += "\nquit\" | bluetoothctl";
    qDebug()<<command;
    system(command.toStdString().c_str());
#endif
}

void BTUtil::setDeviceName(QString name)
{
#ifdef VARIOQT_DESKTOP
    Q_UNUSED(name);
#else
    // Qt's QBluetoothLocalDevice has no local-name setter, so set the BlueZ
    // adapter alias directly over its D-Bus interface. The alias is the name a
    // scanning phone lists; without it BlueZ falls back to the default
    // "BlueZ <version>" name. (bluetoothctl is not installed on the device, so
    // we talk to org.bluez straight through QtDBus.)
    QDBusInterface adapter("org.bluez", "/org/bluez/hci0",
                           "org.freedesktop.DBus.Properties",
                           QDBusConnection::systemBus());
    QDBusReply<void> reply = adapter.call("Set",
                                          "org.bluez.Adapter1",
                                          "Alias",
                                          QVariant::fromValue(QDBusVariant(name)));
    if(!reply.isValid())
        qWarning()<<"BTUtil::setDeviceName failed:"<<reply.error().message();
#endif
}
