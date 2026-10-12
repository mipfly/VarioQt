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

#include "BleCentralHub.h"
#include "Hardware/BTUtil.h"

#include <QDebug>

static const int SCAN_TIMEOUT_MS = 5000;
static const int RESCAN_PERIOD_MS = 60000;

// ============================== BleSerialClient ============================

BleSerialClient::BleSerialClient(const QBluetoothDeviceInfo &device,
                                 const BleSerialProfile &profile, QObject *parent)
    : QObject(parent), mProfile(profile), mAddress(device.address().toString())
{
    mControl = QLowEnergyController::createCentral(device, this);
    mControl->setRemoteAddressType(QLowEnergyController::PublicAddress);

    connect(mControl, SIGNAL(serviceDiscovered(QBluetoothUuid)),
            this, SLOT(serviceDiscovered(QBluetoothUuid)));
    connect(mControl, SIGNAL(connected()), this, SLOT(deviceConnected()));
    connect(mControl, SIGNAL(disconnected()), this, SLOT(deviceDisconnected()));
    connect(mControl, SIGNAL(error(QLowEnergyController::Error)),
            this, SLOT(controllerError(QLowEnergyController::Error)));
    connect(mControl, SIGNAL(discoveryFinished()), this, SLOT(serviceScanDone()));

#ifndef VARIOQT_DESKTOP
    mControl->connectToDevice();
#endif
}

BleSerialClient::~BleSerialClient()
{
    if(mService)
        delete mService;
    if(mControl)
        delete mControl;
}

void BleSerialClient::deviceConnected()
{
    mControl->discoverServices();
}

void BleSerialClient::deviceDisconnected()
{
    mConnected = false;
    emit disconnected(mAddress);
}

void BleSerialClient::serviceDiscovered(const QBluetoothUuid &gatt)
{
    Q_UNUSED(gatt)
}

void BleSerialClient::serviceScanDone()
{
    if(mService)
    {
        delete mService;
        mService = nullptr;
    }

    mService = mControl->createServiceObject(mProfile.serviceUuid, this);
    if(!mService)
    {
        qDebug() << "BleCentralHub:" << mProfile.id << "service not found";
        return;
    }

    connect(mService, SIGNAL(stateChanged(QLowEnergyService::ServiceState)),
            this, SLOT(serviceStateChanged(QLowEnergyService::ServiceState)));
    bindNotificationEpoch(FlightDataRouter::instance().transitionToken());
    mService->discoverDetails();
}

void BleSerialClient::serviceStateChanged(QLowEnergyService::ServiceState state)
{
    if(state != QLowEnergyService::ServiceDiscovered)
        return;

    // Enable notifications on the profile's characteristic (or every notify
    // characteristic if none was specified). The old interfaces skipped this
    // step, which is why they never received data.
    foreach(const QLowEnergyCharacteristic &c, mService->characteristics())
    {
        if(!mProfile.notifyChar.isNull() && c.uuid() != mProfile.notifyChar)
            continue;
        if(c.properties() & QLowEnergyCharacteristic::Notify)
            subscribe(c);
    }
    mConnected = true;
}

void BleSerialClient::subscribe(QLowEnergyCharacteristic characteristic)
{
    QLowEnergyDescriptor cccd = characteristic.descriptor(
        QBluetoothUuid(QBluetoothUuid::ClientCharacteristicConfiguration));
    if(cccd.isValid())
        mService->writeDescriptor(cccd, QByteArray::fromHex("0100")); // notify on
}

void BleSerialClient::bindNotificationEpoch(FlightDataRouter::Token epoch)
{
    disconnect(mNotificationConnection);
    if (!mService) return;
    // A previously queued notification retains the OLD connection's token even
    // after disconnect. Never capture generation when that callback executes.
    mNotificationConnection = connectAcquisitionEpoch(mService, &QLowEnergyService::characteristicChanged,
        this, epoch, [this](FlightDataRouter::Token captured,
                           const QLowEnergyCharacteristic &, const QByteArray &value) {
            receiveNotification(captured, value);
        });
}

void BleSerialClient::retireIngress(FlightDataRouter::Token epoch)
{
    mLines.retire();
    mNotifications.clear();
    bindNotificationEpoch(epoch);
}

void BleSerialClient::receiveNotification(FlightDataRouter::Token epoch, const QByteArray &value)
{
    auto &router = FlightDataRouter::instance();
    if (!router.onOwnerThread() || epoch.generation != router.transitionToken().generation) return;
    // Stamp immediately, including a reentrant notification. Drain afterwards
    // without overwriting the token of an active line dispatch.
    mNotifications.enqueue(qMakePair(router.captureLiveReceipt(), value));
    if (mReceiving) return;
    mReceiving = true;
    struct ReceiveGuard { bool &flag; ~ReceiveGuard() { flag = false; } } guard{mReceiving};
    PublicationScope scope(router);
    while (!mNotifications.isEmpty()) {
        const auto notification = mNotifications.dequeue();
        const auto receipt = notification.first;
        if (mLines.empty()) mLineToken = receipt;
        mLines.append(notification.second);
        QByteArray line;
        while (mLines.takeLine(line)) {
            line.chop(1); // Preserve the previous BLE line API's lack of newline.
            emit acquisitionReady(mProfile.id, {mLineToken, QString(line)});
            emit lineReceived(mProfile.id, QString(line));
            mLineToken = receipt;
        }
    }
}

void BleSerialClient::controllerError(QLowEnergyController::Error error)
{
    qWarning() << "BleCentralHub:" << mProfile.id << "controller error:" << error;
}

// =============================== BleCentralHub =============================

BleCentralHub::BleCentralHub(QObject *parent) : QObject(parent)
{
    qRegisterMetaType<FlightAcquisitionItem>();
    auto &router = FlightDataRouter::instance();
    router.registerResetParticipant("ble-ingress", this, [this, &router](FlightDataRouter::Token epoch) {
        for (auto *client : mClients) client->retireIngress(epoch);
        router.acknowledgeReset("ble-ingress", epoch);
    });
    mDiscoveryAgent = new QBluetoothDeviceDiscoveryAgent(this);
    mDiscoveryAgent->setLowEnergyDiscoveryTimeout(SCAN_TIMEOUT_MS);
    connect(mDiscoveryAgent, &QBluetoothDeviceDiscoveryAgent::deviceDiscovered,
            this, &BleCentralHub::addDevice);

    connect(&mScanTimer, &QTimer::timeout, this, &BleCentralHub::startScan);
}

BleCentralHub *BleCentralHub::fab(QObject *parent)
{
    if(BTUtil::hciDeviceIsAvailable())
        return new BleCentralHub(parent);
    return nullptr;
}

void BleCentralHub::addProfile(const BleSerialProfile &profile)
{
    mProfiles.append(profile);
}

void BleCentralHub::start()
{
    startScan();
    mScanTimer.start(RESCAN_PERIOD_MS);
}

void BleCentralHub::startScan()
{
#ifdef VARIOQT_DESKTOP
    return; // No host BLE discovery.
#else
    // Only rescan while at least one registered peripheral is still missing.
    if(mClients.count() < mProfiles.count())
        mDiscoveryAgent->start(QBluetoothDeviceDiscoveryAgent::LowEnergyMethod);
#endif
}

void BleCentralHub::addDevice(const QBluetoothDeviceInfo &device)
{
    const QString address = device.address().toString();
    if(mClients.contains(address))
        return;

    foreach(const BleSerialProfile &profile, mProfiles)
    {
        if(device.name() != profile.nameMatch)
            continue;

        BleSerialClient *client = new BleSerialClient(device, profile, this);
        connect(client, &BleSerialClient::lineReceived,
                this, &BleCentralHub::lineReceived);
        connect(client, &BleSerialClient::acquisitionReady,
                this, &BleCentralHub::acquisitionReady);
        connect(client, &BleSerialClient::disconnected,
                this, &BleCentralHub::clientDisconnected);
        mClients.insert(address, client);
        return;
    }
}

void BleCentralHub::clientDisconnected(const QString &address)
{
    BleSerialClient *client = mClients.take(address);
    if(client)
        client->deleteLater();
    // A slot re-scan will pick the peripheral back up when it reappears.
}
