#include "Avionics/FlightDataSession.h"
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

#include "BleGattServer.h"
#ifndef Q_OS_WIN
#include "BleUuids.h"
#include "Hardware/BTUtil.h"

#include <QDebug>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusUnixFileDescriptor>

#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>

static const char BLUEZ_SERVICE[]  = "org.bluez";
static const char ADAPTER_PATH[]   = "/org/bluez/hci0";
static const char GATT_MANAGER[]   = "org.bluez.GattManager1";
static const char LEADV_MANAGER[]  = "org.bluez.LEAdvertisingManager1";

static const char ROOT_PATH[]      = "/com/mipfly/ble";
static const char ADV_PATH[]       = "/com/mipfly/ble/adv0";

// A BLE notification carries at most ATT_MTU-3 bytes; 20 is the safe default
// before MTU negotiation. bluetoothd handles the on-air fragmentation for
// larger MTUs, but chunking here keeps us correct on every client.
static const int BLE_CHUNK = 20;

// ============================ BleCharacteristic ============================

BleCharacteristic::BleCharacteristic(const QString &path, const QString &uuid,
                                     const QString &servicePath,
                                     const QStringList &flags, QObject *parent)
    : QObject(parent), mPath(path), mUuid(uuid), mServicePath(servicePath),
      mFlags(flags)
{
    new BleCharacteristicAdaptor(this);
}

BleCharacteristic::~BleCharacteristic()
{
    closeNotifyPipe();
}

void BleCharacteristic::setNotifyPipe(int fd, quint16 mtu)
{
    closeNotifyPipe();
    mNotifyFd = fd;
    mNotifyMtu = mtu;
}

void BleCharacteristic::closeNotifyPipe()
{
    if(mNotifyFd >= 0)
    {
        ::close(mNotifyFd);
        mNotifyFd = -1;
    }
}

void BleCharacteristic::notify(const QByteArray &data)
{
    if(mNotifyFd >= 0)
    {
        // AcquireNotify pipe: each datagram bluetoothd reads becomes one
        // notification, so a whole sentence goes in a single packet (cap at the
        // negotiated MTU). Far fewer packets than the 20-byte fallback.
        const int maxLen = (mNotifyMtu > 3) ? (mNotifyMtu - 3) : BLE_CHUNK;
        for(int i = 0; i < data.size(); i += maxLen)
        {
            const QByteArray chunk = data.mid(i, maxLen);
            if(::send(mNotifyFd, chunk.constData(), chunk.size(), MSG_NOSIGNAL) < 0)
            {
                if(errno == EAGAIN || errno == EWOULDBLOCK)
                    return;         // buffer full: drop this update, keep the pipe
                closeNotifyPipe();  // real error: central unsubscribed/disconnected
                return;
            }
        }
    }
    else if(mNotifying)
    {
        // Fallback: StartNotify + PropertiesChanged, chunked to the minimum
        // ATT MTU since this path gives us no negotiated MTU.
        for(int i = 0; i < data.size(); i += BLE_CHUNK)
            emitValueChanged(data.mid(i, BLE_CHUNK));
    }
}

void BleCharacteristic::emitValueChanged(const QByteArray &chunk)
{
    mValue = chunk;

    // Tell bluetoothd the Value changed; it forwards a notification to every
    // subscribed central.
    QDBusMessage sig = QDBusMessage::createSignal(
        mPath, "org.freedesktop.DBus.Properties", "PropertiesChanged");
    QVariantMap changed;
    changed.insert("Value", chunk);
    sig << QString("org.bluez.GattCharacteristic1") << changed << QStringList();
    QDBusConnection::systemBus().send(sig);
}

BleCharacteristicAdaptor::BleCharacteristicAdaptor(BleCharacteristic *parent)
    : QDBusAbstractAdaptor(parent), mChar(parent)
{
}

QString BleCharacteristicAdaptor::uuid() const { return mChar->mUuid; }
QDBusObjectPath BleCharacteristicAdaptor::service() const { return QDBusObjectPath(mChar->mServicePath); }
QStringList BleCharacteristicAdaptor::flags() const { return mChar->mFlags; }
QByteArray BleCharacteristicAdaptor::value() const { return mChar->mValue; }
bool BleCharacteristicAdaptor::notifying() const { return mChar->mNotifying; }

QByteArray BleCharacteristicAdaptor::ReadValue(const QVariantMap &options)
{
    Q_UNUSED(options)
    return mChar->mValue;
}

void BleCharacteristicAdaptor::WriteValue(const QByteArray &value, const QVariantMap &options)
{
    Q_UNUSED(options)
    mChar->mValue = value;
    emit mChar->dataWritten(value);
}

void BleCharacteristicAdaptor::StartNotify()
{
    mChar->mNotifying = true;
}

void BleCharacteristicAdaptor::StopNotify()
{
    mChar->mNotifying = false;
}

QDBusUnixFileDescriptor BleCharacteristicAdaptor::AcquireNotify(const QVariantMap &options,
                                                               quint16 &mtu)
{
    const quint16 negotiated = options.value("mtu", options.value("MTU", 23)).toUInt();

    // A connected socket pair: bluetoothd reads notifications from the end we
    // return; we write sentences to the end we keep.
    int sv[2];
    if(::socketpair(AF_LOCAL, SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK, 0, sv) != 0)
    {
        qWarning() << "BleGattServer: socketpair failed for AcquireNotify";
        return QDBusUnixFileDescriptor(); // bluetoothd falls back to StartNotify
    }

    QDBusUnixFileDescriptor theirEnd(sv[0]); // duplicates sv[0]
    ::close(sv[0]);
    mChar->setNotifyPipe(sv[1], negotiated);
    mtu = negotiated;
    return theirEnd;
}

// ============================== BleService =================================

BleService::BleService(const QString &path, const QString &uuid, QObject *parent)
    : QObject(parent), mPath(path), mUuid(uuid)
{
    new BleServiceAdaptor(this);
}

BleServiceAdaptor::BleServiceAdaptor(BleService *parent)
    : QDBusAbstractAdaptor(parent), mService(parent)
{
}

QString BleServiceAdaptor::uuid() const { return mService->uuid(); }

// ============================ BleAdvertisement =============================

BleAdvertisement::BleAdvertisement(const QString &path, const QStringList &serviceUuids,
                                   const QString &localName, QObject *parent)
    : QObject(parent), mPath(path), mServiceUuids(serviceUuids), mLocalName(localName)
{
    new BleAdvertisementAdaptor(this);
}

BleAdvertisementAdaptor::BleAdvertisementAdaptor(BleAdvertisement *parent)
    : QDBusAbstractAdaptor(parent), mAdv(parent)
{
}

QStringList BleAdvertisementAdaptor::serviceUuids() const { return mAdv->mServiceUuids; }
QString BleAdvertisementAdaptor::localName() const { return mAdv->mLocalName; }

void BleAdvertisementAdaptor::Release()
{
    // bluetoothd released the advertisement (e.g. adapter reset). Nothing to
    // free here; the object stays registered and can be re-advertised.
    qDebug() << "BLE advertisement released by bluetoothd";
}

// ========================== BleObjectManagerAdaptor ========================

BleObjectManagerAdaptor::BleObjectManagerAdaptor(BleGattServer *parent)
    : QDBusAbstractAdaptor(parent), mServer(parent)
{
}

ManagedObjects BleObjectManagerAdaptor::GetManagedObjects()
{
    return mServer->managedObjects();
}

// ============================== BleGattServer ==============================

BleGattServer::BleGattServer(QObject *parent) : QObject(parent), mRootPath(ROOT_PATH)
{
}

BleGattServer *BleGattServer::fab(QObject *parent)
{
    if(BTUtil::hciDeviceIsAvailable())
        return new BleGattServer(parent);
    return nullptr;
}

void BleGattServer::start()
{
#ifdef VARIOQT_DESKTOP
    return; // No BlueZ registration or advertising.
#else
    if(mStarted)
        return;
    mStarted = true;

    qDBusRegisterMetaType<InterfaceProperties>();
    qDBusRegisterMetaType<ManagedObjects>();

    new BleObjectManagerAdaptor(this);

    buildGatt();
    registerWithBluez();
#endif
}

void BleGattServer::buildGatt()
{
    QString s0 = mRootPath + "/service0";
    QString s1 = mRootPath + "/service1";

    // Nordic UART Service: TX (notify) + RX (write).
    BleService *nus = new BleService(s0, BleUuids::NUS_SERVICE, this);
    mServices.append(nus);

    BleCharacteristic *nusTx = new BleCharacteristic(
        s0 + "/char0", BleUuids::NUS_TX, s0, QStringList() << "notify", this);
    BleCharacteristic *nusRx = new BleCharacteristic(
        s0 + "/char1", BleUuids::NUS_RX, s0,
        QStringList() << "write" << "write-without-response", this);
    mCharacteristics << nusTx << nusRx;
    mNotifyChars << nusTx;

    // HM-10 style serial service: one notify+write characteristic.
    BleService *hm = new BleService(s1, BleUuids::HM_SERVICE, this);
    mServices.append(hm);

    BleCharacteristic *hmChar = new BleCharacteristic(
        s1 + "/char0", BleUuids::HM_CHAR, s1,
        QStringList() << "notify" << "write" << "write-without-response", this);
    mCharacteristics << hmChar;
    mNotifyChars << hmChar;

    // Advertise both services under the name "OneX".
    mAdvertisement = new BleAdvertisement(
        ADV_PATH,
        QStringList() << BleUuids::NUS_SERVICE << BleUuids::HM_SERVICE,
        "OneX", this);
}

ManagedObjects BleGattServer::managedObjects() const
{
    ManagedObjects objects;

    foreach(BleService *s, mServices)
    {
        QVariantMap props;
        props.insert("UUID", s->uuid());
        props.insert("Primary", true);
        InterfaceProperties ifaces;
        ifaces.insert("org.bluez.GattService1", props);
        objects.insert(QDBusObjectPath(s->path()), ifaces);
    }

    foreach(BleCharacteristic *c, mCharacteristics)
    {
        QVariantMap props;
        props.insert("UUID", c->uuid());
        props.insert("Service", QVariant::fromValue(QDBusObjectPath(c->servicePath())));
        props.insert("Flags", c->flags());
        InterfaceProperties ifaces;
        ifaces.insert("org.bluez.GattCharacteristic1", props);
        objects.insert(QDBusObjectPath(c->path()), ifaces);
    }

    return objects;
}

void BleGattServer::registerWithBluez()
{
    QDBusConnection bus = QDBusConnection::systemBus();

    // Export every object. Adaptors are auto-exported with each object.
    if(!bus.registerObject(mRootPath, this))
        qWarning() << "BleGattServer: failed to export root" << mRootPath;
    foreach(BleService *s, mServices)
        if(!bus.registerObject(s->path(), s))
            qWarning() << "BleGattServer: failed to export service" << s->path();
    foreach(BleCharacteristic *c, mCharacteristics)
        if(!bus.registerObject(c->path(), c))
            qWarning() << "BleGattServer: failed to export characteristic" << c->path();
    if(!bus.registerObject(mAdvertisement->path(), mAdvertisement))
        qWarning() << "BleGattServer: failed to export advertisement" << mAdvertisement->path();

    // Register the GATT application and the LE advertisement ASYNCHRONOUSLY.
    // Both calls make bluetoothd call back into us before it replies
    // (GetManagedObjects on the root, GetAll on the advertisement); a blocking
    // call would deadlock because our event loop could not service those
    // callbacks. Async keeps the loop free, so registration completes.
    //
    // The GATT application merges our services into bluetoothd's GATT DB, so it
    // coexists with the classic RFCOMM server. The advertisement adds an LE
    // instance only and does not disable classic scan, so OBEX keeps working.
    callManager(bus, GATT_MANAGER, "RegisterApplication",
                QDBusObjectPath(mRootPath), "RegisterApplication");
    callManager(bus, LEADV_MANAGER, "RegisterAdvertisement",
                QDBusObjectPath(mAdvertisement->path()), "RegisterAdvertisement");
}

void BleGattServer::callManager(const QDBusConnection &bus, const char *iface,
                                const char *method, const QDBusObjectPath &object,
                                const QString &label)
{
    QDBusMessage msg = QDBusMessage::createMethodCall(BLUEZ_SERVICE, ADAPTER_PATH,
                                                      iface, method);
    msg << QVariant::fromValue(object) << QVariant::fromValue(QVariantMap());

    QDBusPendingCallWatcher *watcher =
        new QDBusPendingCallWatcher(bus.asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [label](QDBusPendingCallWatcher *w) {
        QDBusPendingReply<> reply = *w;
        if(reply.isError())
            qWarning() << "BleGattServer" << label << "failed:" << reply.error().message();
        else
            qDebug() << "BleGattServer" << label << "succeeded";
        w->deleteLater();
    });
}

void BleGattServer::broadcast(const QString &nmea)
{
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
    const QByteArray data = nmea.toUtf8();
    foreach(BleCharacteristic *c, mNotifyChars)
        c->notify(data);
}

bool BleGattServer::hasSubscribers() const
{
    foreach(BleCharacteristic *c, mNotifyChars)
        if(c->isSubscribed())
            return true;
    return false;
}
#endif // !Q_OS_WIN
