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

#include "TimezoneManager.h"

#include <QTimeZone>
#include <QFile>
#include <QDebug>

#include <ctime>      // tzset()
#include <cstdlib>    // setenv()

QStringList TimezoneManager::Sregions    = QStringList();
QStringList TimezoneManager::Ssubregions = QStringList();
QString     TimezoneManager::SregionName = QString();

static const QString kZoneinfoBase = QStringLiteral("/usr/share/zoneinfo/posix/");

// ─── helpers ──────────────────────────────────────────────────────────────────

// Populate Sregions from Qt's built-in timezone database (no subprocess needed).
static void ensureRegionsLoaded()
{
    if (!TimezoneManager::Sregions.isEmpty())
        return;

    for (const QByteArray &id : QTimeZone::availableTimeZoneIds()) {
        const QString region = QString::fromUtf8(id).split('/').first();
        if (region.isEmpty())
            continue;
        if (TimezoneManager::Sregions.isEmpty() || TimezoneManager::Sregions.last() != region)
            TimezoneManager::Sregions.append(region);
    }
}

// Populate Ssubregions for the given region.
static void ensureSubRegionsLoaded(const QString &region)
{
    if (region == TimezoneManager::SregionName)
        return;

    QStringList res;
    for (const QByteArray &id : QTimeZone::availableTimeZoneIds()) {
        const QString tzId = QString::fromUtf8(id);
        if (tzId.startsWith(region + '/') || tzId == region)
            res.append(tzId);
    }
    TimezoneManager::Ssubregions = res;
    TimezoneManager::SregionName = region;
}

// ─── constructor ──────────────────────────────────────────────────────────────

TimezoneManager::TimezoneManager()
{
}

// ─── getters ──────────────────────────────────────────────────────────────────

int TimezoneManager::getTimezone() const
{
    return timezone;
}

QStringList TimezoneManager::getRegions()
{
    ensureRegionsLoaded();
    return Sregions;
}

QStringList TimezoneManager::getSubRegions(QString region)
{
    ensureSubRegionsLoaded(region);
    return Ssubregions;
}

QString TimezoneManager::getRegion(int id)
{
    ensureRegionsLoaded();
    if (id < 0 || id >= Sregions.count()) {
        qWarning() << "TimezoneManager::getRegion: index out of range:" << id;
        return QString();
    }
    return Sregions.at(id);
}

QString TimezoneManager::getSubRegion(QString region, int id)
{
    ensureSubRegionsLoaded(region);
    if (id < 0 || id >= Ssubregions.count()) {
        qWarning() << "TimezoneManager::getSubRegion: index out of range:" << id;
        return QString();
    }
    return Ssubregions.at(id);
}

int TimezoneManager::getRegionCount()
{
    ensureRegionsLoaded();
    return Sregions.count();
}

int TimezoneManager::getSubRegionCount(QString region)
{
    ensureSubRegionsLoaded(region);
    return Ssubregions.count();
}

// ─── setters ──────────────────────────────────────────────────────────────────

void TimezoneManager::setTimezone(QString tzName)
{
    VarioQSettings settings;
    settings.setValue("TimezoneManager/TimezoneName", tzName);
    setSystemTimezone(tzName);
}

// Called at startup to restore the previously saved timezone.
void TimezoneManager::setTiemzone()   // original typo preserved for ABI compatibility
{
#if defined(__ARMEL__) || defined(VARIOQT_DESKTOP)
    VarioQSettings settings;
    const QString tzName = settings.value("TimezoneManager/TimezoneName", "UTC").toString();
    setSystemTimezone(tzName);
#endif
}

void TimezoneManager::setSystemTimezone(QString tzName)
{
    // Validate against Qt's database before touching the filesystem.
    if (!QTimeZone(tzName.toUtf8()).isValid()) {
        qWarning() << "TimezoneManager: unknown timezone:" << tzName;
        return;
    }

#ifndef VARIOQT_DESKTOP
    // 1. Persist across reboots: symlink /etc/localtime → zoneinfo file.
    const QString zoneFile = kZoneinfoBase + tzName;
    if (!QFile::exists(zoneFile)) {
        qWarning() << "TimezoneManager: zoneinfo file not found:" << zoneFile;
        return;
    }
    QFile::remove("/etc/localtime");
    if (!QFile::link(zoneFile, "/etc/localtime"))
        qWarning() << "TimezoneManager: failed to symlink /etc/localtime ->" << zoneFile;

#endif
    // Desktop persists only private QSettings and the process-local TZ.
    // 2. Apply immediately to this process (no reboot / re-exec needed).
    setenv("TZ", tzName.toUtf8().constData(), 1 /*overwrite*/);
    tzset();

    qDebug() << "TimezoneManager: timezone set to" << tzName;
}
