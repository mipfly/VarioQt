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

#include "BnepTether.h"

#ifdef Q_OS_WIN
BnepTether::BnepTether(QObject *parent) : QObject(parent) {}
void BnepTether::prepareNetworkManager() {}
QStringList BnepTether::tetherCandidates() { return {}; }
QString BnepTether::preferredAddress() { return {}; }
void BnepTether::setPreferredAddress(const QString &) {}
void BnepTether::connectTo(const QString &) {}
void BnepTether::connectAny() {}
void BnepTether::dropLink() {}
bool BnepTether::linkUp() { return false; }
#else
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusReply>
#include <QDebug>
#include <QFile>
#include <unistd.h>

#include "Application/VarioQSettings.h"
#include "Connectivity/Ble/BleGattServer.h"   // ObjectManager payload typedefs
#include "Connectivity/WiFiManager.h"          // nmcli runner

namespace {
const char *BluezService   = "org.bluez";
const char *AdapterPath    = "/org/bluez/hci0";
const char *NapUuid        = "00001116-0000-1000-8000-00805f9b34fb";
const char *LinkInterface  = "bnep0";
const char *SettingsKey    = "Bluetooth/tetherAddress";

/* NetworkManager side. The profile is bound to the interface name so it
   activates on its own every time bnep0 comes up. The metric keeps it behind
   WiFi (600): both links can be up and traffic still prefers WiFi. */
const char *NmProfile      = "bt-tether";
const char *NmConfPath     = "/etc/NetworkManager/conf.d/90-bt-tether.conf";
const char *NmConfText     = "# Installed by VarioQt: let NetworkManager manage the Bluetooth\n"
                             "# tethering interface although it has no Bluetooth plugin.\n"
                             "[device-bt-tether]\n"
                             "match-device=interface-name:bnep*\n"
                             "managed=1\n";

const int   ConnectTimeoutMs = 30000;   // BlueZ pages the phone; can take seconds
const int   QueryTimeoutMs   = 3000;
const int   NmcliTimeoutMs   = 15000;
} // namespace

BnepTether::BnepTether(QObject *parent) : QObject(parent)
{
    qDBusRegisterMetaType<InterfaceProperties>();
    qDBusRegisterMetaType<ManagedObjects>();
}

void BnepTether::prepareNetworkManager()
{
#ifdef __ARMEL__
    QString output;

    if (!QFile::exists(NmConfPath)) {
        QFile conf(NmConfPath);
        if (conf.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            conf.write(NmConfText);
            conf.close();
            sync();
            WiFiManager::run(QStringList() << "general" << "reload" << "conf",
                             output, NmcliTimeoutMs);
            qDebug() << "BnepTether: installed" << NmConfPath;
        } else {
            qWarning() << "BnepTether: cannot write" << NmConfPath << conf.errorString();
        }
    }

    if (!WiFiManager::run(QStringList() << "-t" << "-f" << "NAME" << "connection" << "show",
                          output, QueryTimeoutMs))
        return;
    if (output.split('\n').contains(NmProfile))
        return;

    const bool ok = WiFiManager::run(QStringList()
                                     << "connection" << "add"
                                     << "type" << "generic"
                                     << "ifname" << LinkInterface
                                     << "con-name" << NmProfile
                                     << "ipv4.method" << "auto"
                                     << "ipv4.route-metric" << "700"
                                     << "ipv6.method" << "ignore"
                                     << "connection.autoconnect" << "yes",
                                     output, NmcliTimeoutMs);
    if (ok)
        qDebug() << "BnepTether: created NetworkManager profile" << NmProfile;
#endif
}

QStringList BnepTether::tetherCandidates()
{
    QDBusMessage call = QDBusMessage::createMethodCall(BluezService, "/",
                                                       "org.freedesktop.DBus.ObjectManager",
                                                       "GetManagedObjects");
    QDBusReply<ManagedObjects> reply = QDBusConnection::systemBus().call(call, QDBus::Block,
                                                                         QueryTimeoutMs);
    if (!reply.isValid()) {
        qDebug() << "BnepTether: GetManagedObjects failed:" << reply.error().message();
        return QStringList();
    }

    QStringList addresses;
    const ManagedObjects objects = reply.value();
    for (auto it = objects.constBegin(); it != objects.constEnd(); ++it) {
        const QVariantMap device = it.value().value("org.bluez.Device1");
        if (device.isEmpty() || !device.value("Paired").toBool())
            continue;
        if (!device.value("UUIDs").toStringList().contains(NapUuid, Qt::CaseInsensitive))
            continue;
        addresses.append(device.value("Address").toString());
    }
    return addresses;
}

QString BnepTether::preferredAddress()
{
    VarioQSettings settings;
    return settings.value(SettingsKey, "").toString();
}

void BnepTether::setPreferredAddress(const QString &address)
{
    VarioQSettings settings;
    settings.setValue(SettingsKey, address);
}

bool BnepTether::linkUp()
{
    // Presence of the interface, as QNetworkInterface::interfaceFromName()
    // reported it, but without its netlink dump of every interface: this runs on
    // the UI thread and such a dump never returns if the network stack is stuck.
    return QFile::exists(QStringLiteral("/sys/class/net/%1/ifindex")
                         .arg(QLatin1String(LinkInterface)));
}

QString BnepTether::devicePath(const QString &address)
{
    QString node = address.toUpper();
    node.replace(':', '_');
    return QString(AdapterPath) + "/dev_" + node;
}

void BnepTether::connectTo(const QString &address)
{
#ifdef VARIOQT_DESKTOP
    emit connectResult(false, address, tr("Unavailable on desktop"));
#else
    if (address.isEmpty())
        return;
    if (!mPending.isEmpty()) {
        qDebug() << "BnepTether: connect to" << mPending << "still in progress";
        return;
    }

    QDBusMessage call = QDBusMessage::createMethodCall(BluezService, devicePath(address),
                                                       "org.bluez.Network1", "Connect");
    call << QString("nap");

    mPending = address;
    QDBusPendingCall pending = QDBusConnection::systemBus().asyncCall(call, ConnectTimeoutMs);
    QDBusPendingCallWatcher *watcher = new QDBusPendingCallWatcher(pending, this);
    connect(watcher, &QDBusPendingCallWatcher::finished,
            this, &BnepTether::connectFinished);
    qDebug() << "BnepTether: connecting to" << address;
#endif
}

void BnepTether::connectFinished(QDBusPendingCallWatcher *watcher)
{
    watcher->deleteLater();
    const QString address = mPending;
    mPending.clear();

    QDBusPendingReply<QString> reply = *watcher;
    if (reply.isError()) {
        // "Already Connected" means the link is fine — BlueZ just refuses to
        // make it twice. Anything else is a real failure: phone out of range,
        // tethering switched off, or the pairing gone stale on the phone.
        const QString message = reply.error().message();
        if (message.contains("Already Connected", Qt::CaseInsensitive)) {
            mLinkedTo = address;
            emit connectResult(true, address, LinkInterface);
            return;
        }
        qDebug() << "BnepTether: connect to" << address << "failed:" << message;
        emit connectResult(false, address, message);
        return;
    }

    mLinkedTo = address;
    qDebug() << "BnepTether: link to" << address << "up on" << reply.value();
    emit connectResult(true, address, reply.value());
}

void BnepTether::connectAny()
{
    if (linkUp() || !mPending.isEmpty())
        return;

    QStringList candidates = tetherCandidates();
    const QString preferred = preferredAddress();
    if (!preferred.isEmpty()) {
        candidates.removeAll(preferred);
        candidates.prepend(preferred);
    }
    if (candidates.isEmpty())
        return;

    mNextCandidate %= candidates.size();
    connectTo(candidates.at(mNextCandidate++));
}

void BnepTether::dropLink()
{
#ifdef VARIOQT_DESKTOP
    return;
#else
    if (mLinkedTo.isEmpty())
        return;

    QDBusMessage call = QDBusMessage::createMethodCall(BluezService, devicePath(mLinkedTo),
                                                       "org.bluez.Network1", "Disconnect");
    QDBusConnection::systemBus().asyncCall(call);
    mLinkedTo.clear();
#endif
}
#endif // !Q_OS_WIN
