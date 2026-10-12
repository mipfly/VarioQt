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

#include "WiFiManager.h"

#include <QDebug>
#include <QHash>
#include <QProcess>

namespace {

const char *NmcliProgram = "nmcli";

/* nmcli --wait bounds how long NetworkManager itself keeps trying; the QProcess
   timeout is deliberately longer so nmcli gets to report its own verdict. */
const int ConnectWaitSec   = 30;
const int ConnectTimeoutMs = 45000;
const int RescanWaitSec    = 15;
const int RescanTimeoutMs  = 25000;
const int QueryTimeoutMs   = 5000;
const int RadioTimeoutMs   = 10000;

} // namespace

bool WiFiManager::run(const QStringList &args, QString &output, int timeoutMs)
{
#ifdef VARIOQT_DESKTOP
    Q_UNUSED(args);
    Q_UNUSED(timeoutMs);
    output = tr("Unavailable on desktop");
    return false;
#else
    QProcess nmcli;
    nmcli.setProcessChannelMode(QProcess::MergedChannels);
    nmcli.start(NmcliProgram, args);

    if (!nmcli.waitForStarted(QueryTimeoutMs)) {
        output = nmcli.errorString();
        qWarning() << "WiFiManager: cannot start nmcli:" << output;
        return false;
    }

    if (!nmcli.waitForFinished(timeoutMs)) {
        nmcli.kill();
        nmcli.waitForFinished(1000);
        output = tr("Timed out");
        qWarning() << "WiFiManager: nmcli" << args << "timed out";
        return false;
    }

    output = QString::fromLocal8Bit(nmcli.readAll());

    const bool ok = nmcli.exitStatus() == QProcess::NormalExit && nmcli.exitCode() == 0;
    if (!ok)
        qWarning() << "WiFiManager: nmcli" << args << "failed:" << output;

    return ok;
#endif
}

/* In terse mode nmcli separates fields with ':' and escapes any ':' or '\'
   occurring inside a field. Splitting on a plain ':' would tear apart every
   SSID that contains one. */
QStringList WiFiManager::splitTerse(const QString &line)
{
    QStringList fields;
    QString     field;

    for (int i = 0; i < line.size(); ++i) {
        const QChar c = line.at(i);

        if (c == '\\' && i + 1 < line.size()) {
            field += line.at(++i);
        } else if (c == ':') {
            fields.append(field);
            field.clear();
        } else {
            field += c;
        }
    }
    fields.append(field);

    return fields;
}

QStringList WiFiManager::terseLines(const QString &output)
{
    QStringList lines;

    for (QString line : output.split('\n')) {
        while (line.endsWith('\r'))
            line.chop(1);
        if (!line.isEmpty())
            lines.append(line);   // not trimmed: an SSID may legitimately end in a space
    }

    return lines;
}

WiFiManager::Result WiFiManager::success(const QString &message)
{
    Result result;
    result.ok      = true;
    result.message = message;
    return result;
}

/* Turn nmcli's diagnostics into something that fits the notification box. */
WiFiManager::Result WiFiManager::failure(const QString &output)
{
    Result result;
    result.ok = false;

    if (output.contains("Secrets were required", Qt::CaseInsensitive) ||
        output.contains("no secrets provided", Qt::CaseInsensitive) ||
        output.contains("secrets are required", Qt::CaseInsensitive))
        result.message = tr("Wrong password");
    else if (output.contains("Timeout", Qt::CaseInsensitive) ||
             output.contains("Timed out", Qt::CaseInsensitive))
        result.message = tr("Timed out");
    else if (output.contains("No network with SSID", Qt::CaseInsensitive) ||
             output.contains("not found", Qt::CaseInsensitive))
        result.message = tr("Not in range");
    else if (output.contains("unknown connection", Qt::CaseInsensitive))
        result.message = tr("Not saved");
    else
        result.message = tr("Failed");

    return result;
}

bool WiFiManager::adapterAvailable() const
{
    QString output;
    if (!run(QStringList() << "-t" << "-f" << "TYPE" << "device" << "status",
             output, QueryTimeoutMs))
        return false;

    return terseLines(output).contains("wifi", Qt::CaseInsensitive);
}

bool WiFiManager::radioEnabled() const
{
    QString output;
    if (!run(QStringList() << "radio" << "wifi", output, QueryTimeoutMs))
        return false;

    return output.trimmed().compare("enabled", Qt::CaseInsensitive) == 0;
}

WiFiManager::Result WiFiManager::setRadioEnabled(bool on) const
{
    QString output;
    const bool ok = run(QStringList() << "radio" << "wifi" << (on ? "on" : "off"),
                        output, RadioTimeoutMs);

    return ok ? success(on ? tr("WiFi on") : tr("WiFi off")) : failure(output);
}

bool WiFiManager::connected() const
{
    QString output;
    if (!run(QStringList() << "-t" << "-f" << "TYPE,STATE" << "device" << "status",
             output, QueryTimeoutMs))
        return false;

    for (const QString &line : terseLines(output)) {
        const QStringList fields = splitTerse(line);
        // STATE can carry a suffix, e.g. "connected (site only)".
        if (fields.size() >= 2 &&
            fields[0].compare("wifi", Qt::CaseInsensitive) == 0 &&
            fields[1].startsWith("connected", Qt::CaseInsensitive))
            return true;
    }

    return false;
}

QStringList WiFiManager::savedProfiles() const
{
    QString output;
    if (!run(QStringList() << "-t" << "-f" << "NAME,TYPE" << "connection" << "show",
             output, QueryTimeoutMs))
        return QStringList();

    QStringList names;
    for (const QString &line : terseLines(output)) {
        const QStringList fields = splitTerse(line);
        if (fields.size() >= 2 && fields[1].contains("wireless"))
            names.append(fields[0]);
    }

    return names;
}

bool WiFiManager::hasSavedProfile(const QString &ssid) const
{
    return savedProfiles().contains(ssid);
}

QList<Ssid> WiFiManager::scan(bool rescan) const
{
    /* --rescan has to be explicit. Left to itself nmcli sweeps the band whenever
       it considers the cached list stale, and blocks until that finishes — about
       5.6 s on this adapter, against 0.12 s for the cache. Since this runs on
       the GUI thread, that difference is the UI freezing. */
    QStringList args;
    if (rescan)
        args << "--wait" << QString::number(RescanWaitSec);
    args << "-t" << "-f" << "SSID,ACTIVE,CHAN,SECURITY,SIGNAL"
         << "device" << "wifi" << "list"
         << "--rescan" << (rescan ? "yes" : "no");

    QString output;
    if (!run(args, output, rescan ? RescanTimeoutMs : QueryTimeoutMs))
        return QList<Ssid>();

    const QStringList saved = savedProfiles();

    QList<Ssid>      networks;
    QHash<QString, int> indexByName;   // nmcli emits one row per access point

    for (const QString &line : terseLines(output)) {
        const QStringList fields = splitTerse(line);
        if (fields.size() < 5)
            continue;

        const QString name = fields[0];
        if (name.isEmpty())
            continue;                  // hidden network — nothing to show or connect to

        Ssid network(name,
                     fields[1].compare("yes", Qt::CaseInsensitive) == 0,
                     fields[2],
                     fields[3],
                     fields[4].toInt());
        network.setSaved(saved.contains(name));

        const int existing = indexByName.value(name, -1);
        if (existing < 0) {
            indexByName.insert(name, networks.size());
            networks.append(network);
            continue;
        }

        /* Same SSID on a second access point: keep one row, the one the user
           would actually get — the connected one, else the stronger signal. */
        const Ssid &kept = networks[existing];
        const bool  better = network.isConnected() != kept.isConnected()
                             ? network.isConnected()
                             : network.getSignal() > kept.getSignal();
        if (better)
            networks[existing] = network;
    }

    return networks;
}

WiFiManager::Result WiFiManager::connectSaved(const QString &ssid) const
{
    const QStringList activate = QStringList()
                                 << "--wait" << QString::number(ConnectWaitSec)
                                 << "connection" << "up" << "id" << ssid;

    QString output;
    bool    ok = run(activate, output, ConnectTimeoutMs);

    /* Pinned to an access point that is not here any more — the same SSID on a
       different router, or a phone hotspot that came back with a new MAC. The
       pin is ours, not the user's, so drop it and try once more rather than
       reporting a network we could have joined as unreachable. */
    if (!ok && !profileBssid(ssid).isEmpty()) {
        setProfileBssid(ssid, QString());
        ok = run(activate, output, ConnectTimeoutMs);
    }

    if (!ok)
        return failure(output);

    pinToAccessPoint(ssid);

    return success(tr("Connected"));
}

WiFiManager::Result WiFiManager::connectWithPassword(const QString &ssid,
                                                     const QString &password) const
{
    /* NetworkManager reuses an existing profile's stored secrets rather than the
       password given here, so a stale profile has to go first — otherwise
       "change the password" would silently retry the old one. */
    if (hasSavedProfile(ssid))
        forget(ssid);

    QStringList args;
    args << "--wait" << QString::number(ConnectWaitSec)
         << "device" << "wifi" << "connect" << ssid;
    if (!password.isEmpty())
        args << "password" << password;

    QString output;
    if (run(args, output, ConnectTimeoutMs)) {
        pinToAccessPoint(ssid);
        return success(tr("Connected"));
    }

    /* nmcli saves the profile even when activation fails, which would leave the
       network looking remembered while holding a password we already know is
       wrong — and offering a "Connect" that cannot ever succeed. Drop it so the
       network goes back to asking for a password. */
    forget(ssid);

    return failure(output);
}

WiFiManager::Result WiFiManager::disconnect(const QString &ssid) const
{
    QString output;
    const bool ok = run(QStringList() << "connection" << "down" << "id" << ssid,
                        output, ConnectTimeoutMs);

    return ok ? success(tr("Disconnected")) : failure(output);
}

WiFiManager::Result WiFiManager::forget(const QString &ssid) const
{
    QString output;
    const bool ok = run(QStringList() << "connection" << "delete" << "id" << ssid,
                        output, QueryTimeoutMs);

    return ok ? success(tr("Password cleared")) : failure(output);
}

QString WiFiManager::activeProfile() const
{
    QString output;
    if (!run(QStringList() << "-t" << "-f" << "NAME,TYPE"
                           << "connection" << "show" << "--active",
             output, QueryTimeoutMs))
        return QString();

    for (const QString &line : terseLines(output)) {
        const QStringList fields = splitTerse(line);
        if (fields.size() >= 2 && fields[1].contains("wireless"))
            return fields[0];
    }

    return QString();
}

/* The access point currently in use, as "AA:BB:CC:DD:EE:FF". */
QString WiFiManager::activeBssid() const
{
    /* --rescan no for the same reason scan() passes it: left to itself nmcli
       sweeps the band whenever it considers its cache stale, and an off-channel
       sweep is exactly what pinning exists to prevent. The access point we are
       associated to is always in the cache anyway. */
    QString output;
    if (!run(QStringList() << "-t" << "-f" << "ACTIVE,BSSID"
                           << "device" << "wifi" << "list" << "--rescan" << "no",
             output, QueryTimeoutMs))
        return QString();

    for (const QString &line : terseLines(output)) {
        // Terse output escapes the colons inside the BSSID, so it has to go
        // through splitTerse rather than a plain split on ':'.
        const QStringList fields = splitTerse(line);
        if (fields.size() >= 2 && fields[0].compare("yes", Qt::CaseInsensitive) == 0)
            return fields[1];
    }

    return QString();
}

QString WiFiManager::profileBssid(const QString &ssid) const
{
    QString output;
    if (!run(QStringList() << "-g" << "802-11-wireless.bssid"
                           << "connection" << "show" << "id" << ssid,
             output, QueryTimeoutMs))
        return QString();

    const QStringList lines = terseLines(output);
    if (lines.isEmpty())
        return QString();

    return splitTerse(lines.first()).value(0);
}

/* An empty bssid clears the pin. */
bool WiFiManager::setProfileBssid(const QString &ssid, const QString &bssid) const
{
    QString output;
    return run(QStringList() << "connection" << "modify" << "id" << ssid
                             << "802-11-wireless.bssid" << bssid,
               output, QueryTimeoutMs);
}

bool WiFiManager::pinToAccessPoint(const QString &ssid) const
{
    /* Cheapest check first, and on its own: a profile that names any access
       point already keeps bgscan out of the configuration, and NetworkManager
       will only have associated us to that one. This is the steady state — it
       runs on every connectivity poll — so it must not reach for the network. */
    if (!profileBssid(ssid).isEmpty())
        return false;

    const QString bssid = activeBssid();
    if (bssid.isEmpty())
        return false;

    if (!setProfileBssid(ssid, bssid))
        return false;

    /* wpa_supplicant is configured when the profile is activated, so bgscan
       only goes away once the profile is brought up again. Costs a few seconds
       of link, once per access point. */
    QString output;
    run(QStringList() << "--wait" << QString::number(ConnectWaitSec)
                      << "connection" << "up" << "id" << ssid,
        output, ConnectTimeoutMs);

    return true;
}
