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

#ifndef WIFIMANAGER_H
#define WIFIMANAGER_H

#include <QCoreApplication>
#include <QList>
#include <QString>
#include <QStringList>

#include "Connectivity/Ssid.h"

/* Synchronous wrapper over nmcli.

   Commands are handed to QProcess as an argument list, never as one string, so
   no shell ever re-parses them: SSIDs and passwords containing spaces, quotes
   or $ are passed through verbatim.

   Every call blocks until nmcli exits or the timeout expires. Connecting can
   take tens of seconds, so the GUI goes through WifiService instead. */
class WiFiManager
{
    Q_DECLARE_TR_FUNCTIONS(WiFiManager)

public:
    struct Result
    {
        bool    ok = false;
        QString message;   // short and already translated — ready to show as-is
    };

    /* State of the WiFi device as NetworkManager reports it ("connected",
       "unavailable", ...), empty when there is none or the query failed. */
    QString deviceState(bool *ok = nullptr) const;

    /* Master WiFi radio switch (rfkill, via NetworkManager). Turning it off
       stops the background scanning that otherwise runs forever whenever no
       known network is in range. The combo WiFi/BT module stays powered for
       Bluetooth — only the WiFi radio goes down. */
    bool   radioEnabled(bool *ok = nullptr) const;   // ok: the query answered
    Result setRadioEnabled(bool on) const;

    /* True while the WiFi device holds an active connection. */
    bool connected() const;

    /* With rescan the adapter sweeps the band again, which takes a few seconds;
       without it nmcli returns the list it already has cached. */
    QList<Ssid> scan(bool rescan = false, bool *ok = nullptr) const;   // ok: nmcli succeeded

    bool hasSavedProfile(const QString &ssid) const;

    /* Connect using the password NetworkManager already stores for the network.
       A failed attempt never changes the profile on disk. */
    Result connectSaved(const QString &ssid) const;

    /* Not connected: look for a saved, pinned network whose name is on the air
       but whose pinned access point is not (another router with the same name,
       or a phone hotspot that came back with a new MAC address). Connect to it
       as connectSaved() does, which re-pins the profile on success and leaves
       it untouched on failure. Networks whose pinned access point is visible
       are left to NetworkManager, which connects to those by itself. */
    Result reconnectMovedNetwork() const;

    /* Connect using this password. An empty password means an open network. A
       stored profile is replaced only after the new password has connected. */
    Result connectWithPassword(const QString &ssid, const QString &password) const;

    Result disconnect(const QString &ssid) const;

    /* Drop the stored profile, so the network asks for a password again. */
    Result forget(const QString &ssid) const;

    /* Name of the WiFi profile currently activated, empty when none is. */
    QString activeProfile() const;

    /* NetworkManager configures wpa_supplicant with "bgscan=simple" for every
       profile that is not tied to one access point ("30:-70:86400", or
       "30:-65:300" once several access points have been seen or with 802.1X).
       This adapter did not survive the off-channel sweep: it stopped receiving
       while still reporting itself associated, and only a firmware reload — a
       USB re-enumeration — brought it back. Naming the access point we are
       already on makes NetworkManager leave bgscan out of the supplicant
       configuration entirely.

       Returns true when the profile had to be changed, which re-activates it. */
    bool pinToAccessPoint(const QString &ssid) const;

    /* Run nmcli with these arguments, capturing stdout+stderr. Shared with the
       other NetworkManager users (Bluetooth tethering) — it is nmcli-generic. */
    static bool        run(const QStringList &args, QString &output, int timeoutMs);

    /* For quitting: running and later commands fail at once. A trial cut short
       this way has changed nothing on disk, as after a power cut. */
    static void        abortCommands(bool abort = true);
    static bool        aborting();

private:
    struct AccessPoint
    {
        QString bssid;
        QString security;   // as nmcli prints it, empty for an open network
        int     signal = 0;
    };

    /* Access points currently advertising this SSID. Sweeps the band only when
       the cached list does not contain what was asked for. */
    QList<AccessPoint> accessPoints(const QString &ssid, const QString &wanted) const;

    Result connectSavedProfile(const QString &ssid) const;
    Result createProfile(const QString &ssid, const QString &password) const;
    Result replacePassword(const QString &ssid, const QString &password) const;

    /* Apply changes in memory only, activate, and write them to disk only after
       the link is confirmed on that access point. On failure the previous values
       are put back in memory; the file on disk is never touched. */
    Result trialConnect(const QString &ssid, const QString &bssid,
                        const QStringList &changes, const QStringList &previous) const;

    /* A profile is selected by its name, or by UUID where `by` says so. */
    bool    activate(const QString &profile, QString &output, const char *by = "id") const;
    bool    modifyProfile(const QString &profile, const QStringList &changes, bool temporary,
                          const char *by = "id") const;
    bool    profileValue(const QString &profile, const QString &property, QString &value,
                         const char *by = "id") const;
    void    removeCreatedProfile(const QString &uuid) const;
    QString activeUuid() const;
    bool    pinUnlocked(const QString &ssid) const;
    QString activeBssid() const;
    static QStringList splitTerse(const QString &line);
    static QStringList terseLines(const QString &output);
    static Result      success(const QString &message);
    static Result      failure(const QString &output);

    QStringList savedProfiles(bool *listed = nullptr) const;
};

#endif // WIFIMANAGER_H
