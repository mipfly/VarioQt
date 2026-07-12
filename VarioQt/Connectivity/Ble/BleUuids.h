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

#ifndef BLEUUIDS_H
#define BLEUUIDS_H

// Shared BLE serial-profile UUIDs, used by both the peripheral role
// (BleGattServer, telemetry out) and later by the central role.
namespace BleUuids {

// Nordic UART Service - the de-facto "BLE serial" profile understood by most
// iOS flight apps. TX notifies the phone; RX lets the phone write back.
static const char NUS_SERVICE[] = "6e400001-b5a3-f393-e0a9-e50e24dcca9e";
static const char NUS_TX[]      = "6e400003-b5a3-f393-e0a9-e50e24dcca9e"; // notify: device -> phone
static const char NUS_RX[]      = "6e400002-b5a3-f393-e0a9-e50e24dcca9e"; // write:  phone -> device

// HM-10 style serial service (16-bit 0xFFE0/0xFFE1, written in full 128-bit
// base form as BlueZ expects on D-Bus).
static const char HM_SERVICE[]  = "0000ffe0-0000-1000-8000-00805f9b34fb";
static const char HM_CHAR[]     = "0000ffe1-0000-1000-8000-00805f9b34fb"; // notify + write

} // namespace BleUuids

#endif // BLEUUIDS_H
