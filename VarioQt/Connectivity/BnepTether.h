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

#ifndef BNEPTETHER_H
#define BNEPTETHER_H

#include <QObject>
#include <QStringList>

class QDBusPendingCallWatcher;

/* Internet over a paired phone's Bluetooth tethering (PAN / BNEP).

   The instrument's image has no NetworkManager Bluetooth plugin and no
   bluetoothctl, so the link is made here, straight over D-Bus:

     org.bluez.Network1.Connect("nap")  on the phone's device object

   BlueZ keeps the link up on its own once made — it survives this application
   restarting, and only Disconnect (or the phone) takes it down — so the state
   here is a hint of what was asked for, not the truth; linkUp() is.

   Addressing is left to NetworkManager. It sees bnep0 as a "bluetooth" device
   it cannot drive and leaves it unmanaged, but a conf.d rule makes it manage
   the interface anyway and a "generic" profile gives it DHCP, DNS and a route
   metric behind WiFi's — so WiFi keeps priority while it is up and the phone
   takes over the moment it is not. prepareNetworkManager() installs both. */
class BnepTether : public QObject
{
    Q_OBJECT
public:
    explicit BnepTether(QObject *parent = nullptr);

    /* Install the NetworkManager rule and profile if they are missing. Runs
       nmcli, which blocks for a while — call it from a worker thread. Does
       nothing on the desktop build. */
    static void prepareNetworkManager();

    /* Paired devices that offer a NAP (tethering) service, as "AA:BB:CC:DD:EE:FF". */
    static QStringList tetherCandidates();

    /* Address the user picked in the Bluetooth menu; tried first. */
    static QString  preferredAddress();
    static void     setPreferredAddress(const QString &address);

    static bool     linkUp();   // bnep0 exists

public slots:
    /* Ask BlueZ for a PAN link to this phone. Asynchronous; the outcome
       arrives on connectResult(). */
    void connectTo(const QString &address);

    /* Try the preferred phone, then the other tethering-capable ones in turn —
       one per call, so a phone that is switched off costs one page timeout per
       minute rather than a burst. */
    void connectAny();

    void dropLink();

signals:
    void connectResult(bool ok, const QString &address, const QString &detail);

private slots:
#ifndef Q_OS_WIN
    void connectFinished(QDBusPendingCallWatcher *watcher);
#endif

private:
    static QString devicePath(const QString &address);

    QString mPending;        // address of the connect in flight, empty if none
    QString mLinkedTo;       // address of the phone the link was made to
    int     mNextCandidate = 0;
};

#endif // BNEPTETHER_H
