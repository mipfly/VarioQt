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

#ifndef BLEGATTSERVER_H
#define BLEGATTSERVER_H

#include <QObject>
#include <QByteArray>
#include <QList>
#include <QMap>
#include <QStringList>
#include <QVariantMap>
#ifdef Q_OS_WIN
#include <QObject>
#include <QString>

class BleGattServer : public QObject
{
    Q_OBJECT
public:
    explicit BleGattServer(QObject *parent = nullptr) : QObject(parent) {}
    static BleGattServer *fab(QObject * = nullptr) { return nullptr; }
    void start() {}
    bool hasSubscribers() const { return false; }

public slots:
    void broadcast(const QString &) {}
};
#else
#include <QDBusConnection>
#include <QDBusObjectPath>
#include <QDBusAbstractAdaptor>
#include <QDBusUnixFileDescriptor>

// org.freedesktop.DBus.ObjectManager payload types:
//   a{sa{sv}}   -> interface name -> properties
//   a{oa{sa{sv}}} -> object path -> interfaces
typedef QMap<QString, QVariantMap> InterfaceProperties;
typedef QMap<QDBusObjectPath, InterfaceProperties> ManagedObjects;
Q_DECLARE_METATYPE(InterfaceProperties)
Q_DECLARE_METATYPE(ManagedObjects)

class BleGattServer;

// ---------------------------------------------------------------------------
// A single GATT characteristic exposed to bluetoothd over D-Bus.
// ---------------------------------------------------------------------------
class BleCharacteristic : public QObject
{
    Q_OBJECT
public:
    BleCharacteristic(const QString &path, const QString &uuid,
                      const QString &servicePath, const QStringList &flags,
                      QObject *parent = nullptr);
    ~BleCharacteristic();

    QString path() const { return mPath; }
    QString uuid() const { return mUuid; }
    QString servicePath() const { return mServicePath; }
    QStringList flags() const { return mFlags; }
    QByteArray value() const { return mValue; }

    // A central is receiving notifications via either mechanism.
    bool isSubscribed() const { return mNotifyFd >= 0 || mNotifying; }

    // Deliver one sentence to the subscribed central. Uses the AcquireNotify
    // pipe (one MTU-sized notification per sentence) when bluetoothd acquired
    // it, otherwise the StartNotify/PropertiesChanged fallback (20-byte chunks).
    void notify(const QByteArray &data);

    // Adopt the notify pipe bluetoothd handed us in AcquireNotify.
    void setNotifyPipe(int fd, quint16 mtu);

signals:
    void dataWritten(const QByteArray &value); // phone -> device (RX)

private:
    friend class BleCharacteristicAdaptor;
    void emitValueChanged(const QByteArray &chunk);
    void closeNotifyPipe();

    QString mPath;
    QString mUuid;
    QString mServicePath;
    QStringList mFlags;
    bool mNotifying = false;   // StartNotify/PropertiesChanged fallback path
    int mNotifyFd = -1;        // AcquireNotify pipe (preferred, MTU-aware)
    quint16 mNotifyMtu = 23;
    QByteArray mValue;
};

// Adaptor exposing org.bluez.GattCharacteristic1 for a BleCharacteristic.
class BleCharacteristicAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.GattCharacteristic1")
    Q_PROPERTY(QString UUID READ uuid)
    Q_PROPERTY(QDBusObjectPath Service READ service)
    Q_PROPERTY(QStringList Flags READ flags)
    Q_PROPERTY(QByteArray Value READ value)
    Q_PROPERTY(bool Notifying READ notifying)
public:
    explicit BleCharacteristicAdaptor(BleCharacteristic *parent);

    QString uuid() const;
    QDBusObjectPath service() const;
    QStringList flags() const;
    QByteArray value() const;
    bool notifying() const;

public slots:
    QByteArray ReadValue(const QVariantMap &options);
    void WriteValue(const QByteArray &value, const QVariantMap &options);
    void StartNotify();
    void StopNotify();
    // Preferred, MTU-aware notify path: bluetoothd hands us a pipe and the
    // negotiated MTU, so each sentence goes as one notification.
    QDBusUnixFileDescriptor AcquireNotify(const QVariantMap &options, quint16 &mtu);

private:
    BleCharacteristic *mChar;
};

// ---------------------------------------------------------------------------
// A GATT primary service exposed to bluetoothd over D-Bus.
// ---------------------------------------------------------------------------
class BleService : public QObject
{
    Q_OBJECT
public:
    BleService(const QString &path, const QString &uuid, QObject *parent = nullptr);
    QString path() const { return mPath; }
    QString uuid() const { return mUuid; }
private:
    QString mPath;
    QString mUuid;
};

class BleServiceAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.GattService1")
    Q_PROPERTY(QString UUID READ uuid)
    Q_PROPERTY(bool Primary READ primary)
public:
    explicit BleServiceAdaptor(BleService *parent);
    QString uuid() const;
    bool primary() const { return true; }
private:
    BleService *mService;
};

// ---------------------------------------------------------------------------
// The LE advertisement (org.bluez.LEAdvertisement1).
// ---------------------------------------------------------------------------
class BleAdvertisement : public QObject
{
    Q_OBJECT
public:
    BleAdvertisement(const QString &path, const QStringList &serviceUuids,
                     const QString &localName, QObject *parent = nullptr);
    QString path() const { return mPath; }
private:
    friend class BleAdvertisementAdaptor;
    QString mPath;
    QStringList mServiceUuids;
    QString mLocalName;
};

class BleAdvertisementAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.LEAdvertisement1")
    Q_PROPERTY(QString Type READ type)
    Q_PROPERTY(QStringList ServiceUUIDs READ serviceUuids)
    Q_PROPERTY(QString LocalName READ localName)
public:
    explicit BleAdvertisementAdaptor(BleAdvertisement *parent);
    QString type() const { return QStringLiteral("peripheral"); }
    QStringList serviceUuids() const;
    QString localName() const;
public slots:
    void Release();
private:
    BleAdvertisement *mAdv;
};

// ---------------------------------------------------------------------------
// ObjectManager on the application root - bluetoothd enumerates the whole GATT
// tree through this at RegisterApplication() time.
// ---------------------------------------------------------------------------
class BleObjectManagerAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.DBus.ObjectManager")
public:
    explicit BleObjectManagerAdaptor(BleGattServer *parent);
public slots:
    ManagedObjects GetManagedObjects();
signals:
    void InterfacesAdded(const QDBusObjectPath &object, InterfaceProperties interfaces);
    void InterfacesRemoved(const QDBusObjectPath &object, const QStringList &interfaces);
private:
    BleGattServer *mServer;
};

// ---------------------------------------------------------------------------
// The BLE telemetry peripheral. Registers a GATT application and an LE
// advertisement directly with bluetoothd (Qt's peripheral role cannot coexist
// with bluetoothd on this platform). Public interface mirrors BTServer so the
// telemetry fan-out in BTServer stays unchanged.
// ---------------------------------------------------------------------------
class BleGattServer : public QObject
{
    Q_OBJECT
    explicit BleGattServer(QObject *parent = nullptr);
public:
    static BleGattServer *fab(QObject *parent = nullptr);

    void start();

    // True while at least one central is subscribed to a notify characteristic.
    // Lets BTServer generate telemetry for BLE-only clients (no classic socket).
    bool hasSubscribers() const;

public slots:
    // Push one NMEA sentence to every subscribed central (chunked to the ATT
    // MTU). Safe to call with no client connected.
    void broadcast(const QString &nmea);

private:
    friend class BleObjectManagerAdaptor;
    ManagedObjects managedObjects() const;
    void buildGatt();
    void registerWithBluez();
    void callManager(const QDBusConnection &bus, const char *iface,
                     const char *method, const QDBusObjectPath &object,
                     const QString &label);

    QString mRootPath;
    BleAdvertisement *mAdvertisement = nullptr;
    QList<BleService *> mServices;
    QList<BleCharacteristic *> mCharacteristics;
    QList<BleCharacteristic *> mNotifyChars;
    bool mStarted = false;
};
#endif // !Q_OS_WIN

#endif // BLEGATTSERVER_H
