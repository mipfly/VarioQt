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

#include <algorithm>
#include <atomic>

#include <QDebug>
#include <QElapsedTimer>
#include <QHash>
#include <QMutex>
#include <QProcess>
#include <QUuid>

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

const char *UuidProperty    = "connection.uuid";
const char *NameProperty    = "connection.id";
const char *AutoProperty    = "connection.autoconnect";
const char *SsidProperty    = "802-11-wireless.ssid";
const char *BssidProperty   = "802-11-wireless.bssid";
const char *KeyMgmtProperty = "802-11-wireless-security.key-mgmt";
const char *PskProperty     = "802-11-wireless-security.psk";
const char *WepProperty     = "802-11-wireless-security.wep-key0";

/* The connectivity poll pins from a worker thread. It must not write a profile
   to disk while a trial from the menu holds unvalidated values in memory. */
QMutex profileMutex;

std::atomic<bool> abortRequested(false);

#ifndef VARIOQT_DESKTOP
/* Arguments that follow these words are secrets and never reach the log. */
QStringList redacted(const QStringList &args)
{
    QStringList safe = args;

    for (int i = 0; i + 1 < safe.size(); ++i) {
        if (args[i] == "password" || args[i] == PskProperty || args[i] == WepProperty)
            safe[i + 1] = "<hidden>";
    }

    return safe;
}
#endif

bool compatible(const QString &keyMgmt, const QString &security)
{
    const bool enterprise = security.contains("802.1X");

    if (keyMgmt.isEmpty())
        return security.isEmpty() || security == "--";
    if (keyMgmt == "none")
        return security.contains("WEP");
    if (keyMgmt == "wpa-psk")
        return !enterprise && (security.contains("WPA1") || security.contains("WPA2"));
    if (keyMgmt == "sae")
        return security.contains("WPA3");
    if (keyMgmt == "owe")
        return security.contains("OWE");

    return enterprise;
}

} // namespace

void WiFiManager::abortCommands(bool abort)
{
    abortRequested = abort;
}

bool WiFiManager::aborting()
{
    return abortRequested;
}

bool WiFiManager::run(const QStringList &args, QString &output, int timeoutMs)
{
#ifdef VARIOQT_DESKTOP
    Q_UNUSED(args);
    Q_UNUSED(timeoutMs);
    output = tr("Unavailable on desktop");
    return false;
#else
    if (abortRequested) {
        output = tr("Timed out");
        return false;
    }

    QProcess nmcli;
    nmcli.setProcessChannelMode(QProcess::MergedChannels);
    nmcli.start(NmcliProgram, args);

    const QStringList logged = redacted(args);

    if (!nmcli.waitForStarted(QueryTimeoutMs)) {
        output = nmcli.errorString();
        qWarning() << "WiFiManager: cannot start nmcli:" << output;
        return false;
    }

    // In slices, so that quitting does not wait for a long activation.
    QElapsedTimer elapsed;
    elapsed.start();
    bool finished = nmcli.waitForFinished(100);
    while (!finished && nmcli.state() != QProcess::NotRunning &&
           !abortRequested && elapsed.elapsed() < timeoutMs)
        finished = nmcli.waitForFinished(100);

    if (!finished && nmcli.state() != QProcess::NotRunning) {
        nmcli.kill();
        nmcli.waitForFinished(1000);
        output = tr("Timed out");
        qWarning() << "WiFiManager: nmcli" << logged << "timed out";
        return false;
    }

    output = QString::fromLocal8Bit(nmcli.readAll());

    const bool ok = nmcli.exitStatus() == QProcess::NormalExit && nmcli.exitCode() == 0;
    if (!ok) {
        /* Where credentials are in play, log only the kind of failure: nmcli's
           own text is not under our control. */
        const bool sensitive = args.contains("-s") || args.contains("up") ||
                               args.contains("add") || args.contains("modify");
        qWarning() << "WiFiManager: nmcli" << logged << "failed:"
                   << (sensitive ? failure(output).message : output);
    }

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

    /* "Wrong password" only when the password itself was rejected. NetworkManager
       asks for secrets again after any handshake that did not complete — a bad
       password, but also a lost or stalled link — so that is not proof. */
    if (output.contains("NetworkManager is not running", Qt::CaseInsensitive) ||
        output.contains("Could not create NMClient", Qt::CaseInsensitive) ||
        output.contains("GDBus.Error", Qt::CaseInsensitive))
        result.message = tr("No network service");
    else if (output.contains("psk: property is invalid", Qt::CaseInsensitive) ||
             output.contains("wep-key0: property is invalid", Qt::CaseInsensitive))
        result.message = tr("Wrong password");
    else if (output.contains("Secrets were required", Qt::CaseInsensitive) ||
             output.contains("no secrets provided", Qt::CaseInsensitive) ||
             output.contains("secrets are required", Qt::CaseInsensitive))
        result.message = tr("Auth failed");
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

QString WiFiManager::deviceState(bool *ok) const
{
    QString output;
    const bool answered = run(QStringList() << "-t" << "-f" << "TYPE,STATE" << "device" << "status",
                              output, QueryTimeoutMs);
    if (ok)
        *ok = answered;
    if (!answered)
        return QString();

    for (const QString &line : terseLines(output)) {
        const QStringList fields = splitTerse(line);
        if (fields.size() >= 2 && fields[0].compare("wifi", Qt::CaseInsensitive) == 0)
            return fields[1];
    }

    return QString();
}

bool WiFiManager::radioEnabled(bool *ok) const
{
    QString output;
    const bool answered = run(QStringList() << "radio" << "wifi", output, QueryTimeoutMs);
    if (ok)
        *ok = answered;

    return answered && output.trimmed().compare("enabled", Qt::CaseInsensitive) == 0;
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

QStringList WiFiManager::savedProfiles(bool *listed) const
{
    QString output;
    const bool ok = run(QStringList() << "-t" << "-f" << "NAME,TYPE" << "connection" << "show",
                        output, QueryTimeoutMs);
    if (listed)
        *listed = ok;
    if (!ok)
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

QList<Ssid> WiFiManager::scan(bool rescan, bool *ok) const
{
    /* --rescan has to be explicit. Left to itself nmcli sweeps the band whenever
       it considers the cached list stale, and blocks until that finishes — about
       5.6 s on this adapter, against 0.12 s for the cache, which is why
       polling uses the cache only. */
    QStringList args;
    if (rescan)
        args << "--wait" << QString::number(RescanWaitSec);
    args << "-t" << "-f" << "SSID,ACTIVE,CHAN,SECURITY,SIGNAL"
         << "device" << "wifi" << "list"
         << "--rescan" << (rescan ? "yes" : "no");

    QString output;
    const bool listed = run(args, output, rescan ? RescanTimeoutMs : QueryTimeoutMs);
    if (ok)
        *ok = listed;
    if (!listed)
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

QList<WiFiManager::AccessPoint> WiFiManager::accessPoints(const QString &ssid,
                                                          const QString &wanted) const
{
    QList<AccessPoint> found;

    for (const bool rescan : { false, true }) {
        QStringList args;
        if (rescan)
            args << "--wait" << QString::number(RescanWaitSec);
        args << "-t" << "-f" << "SSID,BSSID,SECURITY,SIGNAL"
             << "device" << "wifi" << "list"
             << "--rescan" << (rescan ? "yes" : "no");

        QString output;
        if (!run(args, output, rescan ? RescanTimeoutMs : QueryTimeoutMs))
            continue;   // a refused sweep leaves the cached answer standing

        QList<AccessPoint> seen;
        bool               hasWanted = false;
        for (const QString &line : terseLines(output)) {
            const QStringList fields = splitTerse(line);
            if (fields.size() < 4 || fields[0] != ssid || fields[1].isEmpty())
                continue;

            AccessPoint ap;
            ap.bssid    = fields[1];
            ap.security = fields[2];
            ap.signal   = fields[3].toInt();
            seen.append(ap);
            hasWanted = hasWanted || ap.bssid.compare(wanted, Qt::CaseInsensitive) == 0;
        }
        found = seen;

        if (wanted.isEmpty() ? !found.isEmpty() : hasWanted)
            break;
    }

    // Strongest first, so "the first compatible one" is also the best one.
    std::stable_sort(found.begin(), found.end(),
                     [](const AccessPoint &a, const AccessPoint &b) { return a.signal > b.signal; });

    return found;
}

bool WiFiManager::profileValue(const QString &profile, const QString &property,
                               QString &value, const char *by) const
{
    QStringList args;
    args << "-e" << "no";
    if (property == PskProperty || property == WepProperty)
        args << "-s";
    args << "-g" << property << "connection" << "show" << by << profile;

    QString output;
    if (!run(args, output, QueryTimeoutMs))
        return false;

    while (output.endsWith('\n') || output.endsWith('\r'))
        output.chop(1);   // not trimmed: a password may end in a space
    value = output;

    return true;
}

bool WiFiManager::modifyProfile(const QString &profile, const QStringList &changes,
                                bool temporary, const char *by) const
{
    QStringList args;
    args << "connection" << "modify";
    if (temporary)
        args << "--temporary";
    args << by << profile << changes;

    QString output;
    return run(args, output, QueryTimeoutMs);
}

bool WiFiManager::activate(const QString &profile, QString &output, const char *by) const
{
    return run(QStringList() << "--wait" << QString::number(ConnectWaitSec)
                             << "connection" << "up" << by << profile,
               output, ConnectTimeoutMs);
}

WiFiManager::Result WiFiManager::trialConnect(const QString &ssid, const QString &bssid,
                                              const QStringList &changes,
                                              const QStringList &previous) const
{
    /* --temporary keeps the change in NetworkManager's memory and /run, so a
       crash, a hang or a power cut leaves the profile on disk as it was. */
    if (!modifyProfile(ssid, changes, true)) {
        modifyProfile(ssid, previous, true);   // in case it was applied in part
        return failure(QString());
    }

    QString    output;
    const bool up = activate(ssid, output);
    const bool confirmed = up && activeProfile() == ssid &&
                           activeBssid().compare(bssid, Qt::CaseInsensitive) == 0;

    if (!confirmed) {
        if (!modifyProfile(ssid, previous, true))
            qWarning() << "WiFiManager: previous settings return at the next restart";
        return failure(up ? QString() : output);
    }

    // A persistent modify writes everything now held in memory.
    if (!modifyProfile(ssid, changes, false)) {
        Result result = failure(QString());
        result.message = tr("Not saved");
        return result;
    }

    return success(tr("Connected"));
}

WiFiManager::Result WiFiManager::connectSaved(const QString &ssid) const
{
    QMutexLocker lock(&profileMutex);

    return connectSavedProfile(ssid);
}

WiFiManager::Result WiFiManager::connectSavedProfile(const QString &ssid) const
{
    QString pinned;
    if (!profileValue(ssid, BssidProperty, pinned))
        return failure(QString());

    const QList<AccessPoint> aps = accessPoints(ssid, pinned);

    bool pinnedVisible = false;
    for (const AccessPoint &ap : aps)
        pinnedVisible = pinnedVisible || ap.bssid.compare(pinned, Qt::CaseInsensitive) == 0;

    /* Our access point is there, or the network is not visible at all: try the
       profile as it stands and change nothing, whatever the outcome. */
    if (!pinned.isEmpty() && (pinnedVisible || aps.isEmpty())) {
        QString output;
        return activate(ssid, output) ? success(tr("Connected")) : failure(output);
    }

    // An unpinned profile is never activated as it is: bgscan would come with it.
    Result notInRange = failure(QStringLiteral("No network with SSID"));
    if (aps.isEmpty())
        return notInRange;

    QString keyMgmt;
    if (!profileValue(ssid, KeyMgmtProperty, keyMgmt))
        return failure(QString());

    /* The same SSID on a different router, or a phone hotspot back with a new
       MAC: try the strongest access point the stored security still fits. */
    for (const AccessPoint &ap : aps) {
        if (compatible(keyMgmt, ap.security))
            return trialConnect(ssid, ap.bssid,
                                QStringList() << BssidProperty << ap.bssid,
                                QStringList() << BssidProperty << pinned);
    }

    return failure(QString());
}

WiFiManager::Result WiFiManager::reconnectMovedNetwork() const
{
    QMutexLocker lock(&profileMutex);

    bool listed = false;
    const QStringList saved = savedProfiles(&listed);
    if (!listed)
        return failure(QString());

    for (const QString &ssid : saved) {
        QString pinned;
        if (!profileValue(ssid, BssidProperty, pinned) || pinned.isEmpty())
            continue;   // unpinned: NetworkManager auto-connects it as it stands

        const QList<AccessPoint> aps = accessPoints(ssid, pinned);
        if (aps.isEmpty())
            continue;   // the network is not on the air

        bool pinnedVisible = false;
        for (const AccessPoint &ap : aps)
            pinnedVisible = pinnedVisible || ap.bssid.compare(pinned, Qt::CaseInsensitive) == 0;
        if (pinnedVisible)
            continue;   // NetworkManager connects to the pinned access point by itself

        const Result result = connectSavedProfile(ssid);
        if (result.ok)
            return result;
    }

    return failure(QStringLiteral("No moved network"));
}

WiFiManager::Result WiFiManager::connectWithPassword(const QString &ssid,
                                                     const QString &password) const
{
    QMutexLocker lock(&profileMutex);

    /* Without a trustworthy list a stored profile could be taken for a new one,
       and then be deleted when the attempt fails. */
    bool       listed = false;
    const bool saved = savedProfiles(&listed).contains(ssid);
    if (!listed)
        return failure(QString());

    if (!saved)
        return createProfile(ssid, password);

    return password.isEmpty() ? connectSavedProfile(ssid) : replacePassword(ssid, password);
}

QString WiFiManager::activeUuid() const
{
    QString output;
    if (!run(QStringList() << "-t" << "-f" << "UUID,TYPE"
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

void WiFiManager::removeCreatedProfile(const QString &uuid) const
{
    // By UUID only: never a profile that merely shares the name.
    QString output;
    if (!run(QStringList() << "connection" << "delete" << "uuid" << uuid,
             output, QueryTimeoutMs))
        qWarning() << "WiFiManager: new profile not removed; it stays pinned, autoconnect off";
}

WiFiManager::Result WiFiManager::createProfile(const QString &ssid,
                                               const QString &password) const
{
    // Pinned from the first association: no BSSID, no attempt.
    QString bssid;
    QString keyMgmt;   // empty for an open network
    for (const AccessPoint &ap : accessPoints(ssid, QString())) {
        const bool open = ap.security.isEmpty() || ap.security == "--";

        if (password.isEmpty()) {
            if (!open && ap.security != "OWE")
                continue;
            keyMgmt = open ? QString() : QStringLiteral("owe");
        } else {
            if (open || ap.security.contains("802.1X"))
                continue;
            if (ap.security.contains("WEP"))
                keyMgmt = "none";
            else if (compatible("wpa-psk", ap.security))
                keyMgmt = "wpa-psk";
            else if (compatible("sae", ap.security))
                keyMgmt = "sae";
            else
                continue;
        }
        bssid = ap.bssid;
        break;
    }
    if (bssid.isEmpty())
        return failure(QStringLiteral("No network with SSID"));

    const QString uuid = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const char   *secretProperty = keyMgmt == "none" ? WepProperty : PskProperty;

    /* Written out here rather than left to "device wifi connect", which was seen
       on the instrument to leave a profile without a BSSID and set to connect on
       its own. This one is pinned and stays passive until it has proved itself,
       whatever happens to this process or to the instrument in between. */
    QStringList args;
    args << "connection" << "add" << "type" << "wifi"
         << "con-name" << ssid << "ifname" << "*" << "ssid" << ssid
         << UuidProperty << uuid
         << AutoProperty << "no"
         << BssidProperty << bssid;
    if (!keyMgmt.isEmpty())
        args << KeyMgmtProperty << keyMgmt;
    if (!password.isEmpty())
        args << secretProperty << password;

    QString output;
    if (!run(args, output, QueryTimeoutMs)) {
        removeCreatedProfile(uuid);   // a timed-out add may still have saved it
        return failure(output);
    }

    // Read back what was really stored before letting the radio near it.
    const auto stored = [&](const char *property, const QString &expected,
                            Qt::CaseSensitivity sensitivity = Qt::CaseSensitive) {
        QString value;
        if (profileValue(uuid, property, value, "uuid") &&
            value.compare(expected, sensitivity) == 0)
            return true;
        qWarning() << "WiFiManager: new profile has an unexpected" << property;
        return false;
    };

    if (!stored(UuidProperty, uuid) ||
        !stored(NameProperty, ssid) ||
        !stored(SsidProperty, ssid) ||
        !stored(AutoProperty, QStringLiteral("no")) ||
        !stored(BssidProperty, bssid, Qt::CaseInsensitive) ||
        !stored(KeyMgmtProperty, keyMgmt) ||
        (!password.isEmpty() && !stored(secretProperty, password))) {
        removeCreatedProfile(uuid);
        return failure(QString());
    }

    const bool up = activate(uuid, output, "uuid");
    const bool confirmed = up && activeUuid() == uuid &&
                           activeBssid().compare(bssid, Qt::CaseInsensitive) == 0;

    if (!confirmed) {
        removeCreatedProfile(uuid);
        return failure(up ? QString() : output);
    }

    if (!modifyProfile(uuid, QStringList() << AutoProperty << "yes", false, "uuid")) {
        Result result = failure(QString());
        result.message = tr("Not saved");
        return result;
    }

    return success(tr("Connected"));
}

WiFiManager::Result WiFiManager::replacePassword(const QString &ssid,
                                                 const QString &password) const
{
    QString pinned;
    QString keyMgmt;
    if (!profileValue(ssid, BssidProperty, pinned) ||
        !profileValue(ssid, KeyMgmtProperty, keyMgmt))
        return failure(QString());

    // A single password cannot describe 802.1X or OWE; leave those untouched.
    if (!keyMgmt.isEmpty() && keyMgmt != "none" && keyMgmt != "wpa-psk" && keyMgmt != "sae")
        return failure(QString());

    const QList<AccessPoint> aps = accessPoints(ssid, pinned);
    if (aps.isEmpty())
        return failure(QStringLiteral("No network with SSID"));

    // Prefer the access point already pinned, else the strongest usable one.
    AccessPoint target;
    for (const AccessPoint &ap : aps) {
        const bool usable = !ap.security.contains("802.1X") &&
                            (ap.security.contains("WEP") || ap.security.contains("WPA"));
        if (!usable)
            continue;
        if (target.bssid.isEmpty() || ap.bssid.compare(pinned, Qt::CaseInsensitive) == 0)
            target = ap;
    }
    if (target.bssid.isEmpty())
        return failure(QString());

    // Keep the stored key management while the access point still offers it.
    QString newKeyMgmt = keyMgmt;
    if (keyMgmt.isEmpty() || !compatible(keyMgmt, target.security)) {
        if (target.security.contains("WEP"))
            newKeyMgmt = "none";
        else if (compatible("wpa-psk", target.security))
            newKeyMgmt = "wpa-psk";
        else
            newKeyMgmt = "sae";
    }

    const QString secretProperty = newKeyMgmt == "none" ? WepProperty : PskProperty;
    const QString oldProperty = keyMgmt == "none" ? WepProperty : PskProperty;

    // Needed to put memory back. Without it, do not start.
    QString oldSecret;
    if (!keyMgmt.isEmpty() && !profileValue(ssid, oldProperty, oldSecret))
        return failure(QString());

    QStringList changes;
    changes << KeyMgmtProperty << newKeyMgmt
            << secretProperty << password
            << BssidProperty << target.bssid;

    QStringList previous;
    if (keyMgmt.isEmpty())
        previous << "remove" << "802-11-wireless-security";
    else
        previous << KeyMgmtProperty << keyMgmt << oldProperty << oldSecret;
    previous << BssidProperty << pinned;

    return trialConnect(ssid, target.bssid, changes, previous);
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

bool WiFiManager::pinToAccessPoint(const QString &ssid) const
{
    QMutexLocker lock(&profileMutex);

    return pinUnlocked(ssid);
}

bool WiFiManager::pinUnlocked(const QString &ssid) const
{
    /* Cheapest check first, and on its own: a profile that names any access
       point already keeps bgscan out of the configuration, and NetworkManager
       will only have associated us to that one. This is the steady state — it
       runs on every connectivity poll — so it must not reach for the network.
       A query that fails says nothing about the profile: leave it alone. */
    QString pinned;
    if (!profileValue(ssid, BssidProperty, pinned) || !pinned.isEmpty())
        return false;

    /* The caller named the profile before taking the lock. If the link has moved
       on, the access point in use belongs to some other network. */
    if (activeProfile() != ssid)
        return false;

    const QString bssid = activeBssid();
    if (bssid.isEmpty())
        return false;

    if (!modifyProfile(ssid, QStringList() << BssidProperty << bssid, false))
        return false;

    /* wpa_supplicant is configured when the profile is activated, so bgscan
       only goes away once the profile is brought up again. Costs a few seconds
       of link, once per access point. */
    QString output;
    activate(ssid, output);

    return true;
}
