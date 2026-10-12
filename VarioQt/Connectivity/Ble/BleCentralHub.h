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

#ifndef BLECENTRALHUB_H
#define BLECENTRALHUB_H

#include "BleSerialProfile.h"
#include "Avionics/FlightDataRouter.h"

#include <QObject>
#include <QHash>
#include <QQueue>
#include <QList>
#include <QTimer>
#include <QBluetoothDeviceDiscoveryAgent>
#include <QBluetoothDeviceInfo>
#include <QLowEnergyController>
#include <QLowEnergyService>

// Connects to one BLE peripheral matching a BleSerialProfile and streams its
// line-based data. This is the generic replacement for the old per-device
// Bluetooth*Interface classes; unlike them it also enables notifications
// (writes the CCCD) so data actually flows.
class BleSerialClient : public QObject
{
    Q_OBJECT
public:
    BleSerialClient(const QBluetoothDeviceInfo &device,
                    const BleSerialProfile &profile, QObject *parent = nullptr);
    ~BleSerialClient();

    QString profileId() const { return mProfile.id; }
    bool connected() const { return mConnected; }
    void retireIngress(FlightDataRouter::Token token);

signals:
    void lineReceived(const QString &profileId, const QString &line);
    void acquisitionReady(const QString &profileId, FlightAcquisitionItem item);
    void disconnected(const QString &address);

private slots:
    void deviceConnected();
    void deviceDisconnected();
    void serviceDiscovered(const QBluetoothUuid &gatt);
    void serviceScanDone();
    void serviceStateChanged(QLowEnergyService::ServiceState state);
    void controllerError(QLowEnergyController::Error error);

private:
    void subscribe(QLowEnergyCharacteristic characteristic);

    BleSerialProfile mProfile;
    QString mAddress;
    QLowEnergyController *mControl = nullptr;
    QLowEnergyService *mService = nullptr;
    bool mConnected = false;
    AcquisitionLineBuffer mLines;
    bool mReceiving = false;
    QQueue<QPair<FlightDataRouter::Token, QByteArray>> mNotifications;
    FlightDataRouter::Token mLineToken;
    QMetaObject::Connection mNotificationConnection;
    void bindNotificationEpoch(FlightDataRouter::Token token);
    void receiveNotification(FlightDataRouter::Token epoch, const QByteArray &value);
};

// Owns a single discovery agent and connects to every registered peripheral
// profile it finds. Adding a peripheral is one addProfile() call.
class BleCentralHub : public QObject
{
    Q_OBJECT
    explicit BleCentralHub(QObject *parent = nullptr);
public:
    static BleCentralHub *fab(QObject *parent = nullptr);

    void addProfile(const BleSerialProfile &profile);
    void start();

signals:
    // A complete line arrived from the peripheral registered under profileId.
    void lineReceived(const QString &profileId, const QString &line);
    void acquisitionReady(const QString &profileId, FlightAcquisitionItem item);

private slots:
    void startScan();
    void addDevice(const QBluetoothDeviceInfo &device);
    void clientDisconnected(const QString &address);

private:
    QBluetoothDeviceDiscoveryAgent *mDiscoveryAgent = nullptr;
    QTimer mScanTimer;
    QList<BleSerialProfile> mProfiles;
    QHash<QString, BleSerialClient *> mClients; // keyed by device address
};

#endif // BLECENTRALHUB_H
