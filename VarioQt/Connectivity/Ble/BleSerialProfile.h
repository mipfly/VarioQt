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

#ifndef BLESERIALPROFILE_H
#define BLESERIALPROFILE_H

#include <QString>
#include <QBluetoothUuid>

// Describes one BLE peripheral the instrument can connect to as a central and
// read a line-based (NMEA-style) serial stream from. Adding support for a new
// sensor is a matter of registering another profile with BleCentralHub - no new
// class required.
struct BleSerialProfile
{
    QString id;                   // stable identifier, e.g. "speed", "prometeus"
    QString nameMatch;            // advertised device name to match on discovery
    QBluetoothUuid serviceUuid;   // GATT service carrying the serial stream
    QBluetoothUuid notifyChar;    // characteristic that notifies incoming data;
                                  // null -> subscribe to every notify
                                  // characteristic in the service
};

#endif // BLESERIALPROFILE_H
