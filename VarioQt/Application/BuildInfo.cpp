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

#include "BuildInfo.h"

// Defined by the source generated at every build (build/buildinfo.sh).
extern "C" {
extern const char varioqt_build_commit[];
extern const char varioqt_build_state[];
extern const char varioqt_build_date[];
extern const char varioqt_build_time[];
}

QString BuildInfo::commit() { return QString::fromLatin1(varioqt_build_commit); }

QString BuildInfo::commitShort()
{
    const QString full = commit();
    return full.size() == 40 ? full.left(7) : QStringLiteral("unknown");
}

QString BuildInfo::state() { return QString::fromLatin1(varioqt_build_state); }

bool BuildInfo::modified() { return state() == QLatin1String("dirty"); }

QString BuildInfo::date() { return QString::fromLatin1(varioqt_build_date); }

QString BuildInfo::time() { return QString::fromLatin1(varioqt_build_time); }

QString BuildInfo::dateTimeUtc()
{
    if (date() == QLatin1String("unknown") || time() == QLatin1String("unknown"))
        return QStringLiteral("unknown");
    return date() + QLatin1Char(' ') + time() + QStringLiteral(" UTC");
}

QString BuildInfo::platform()
{
#if defined(__ARMEL__)
    return QStringLiteral("OneX ARM");
#elif defined(VARIOQT_DESKTOP_SIMULATOR)
    return QStringLiteral("Simulator");
#elif defined(VARIOQT_DESKTOP)
    return QStringLiteral("Desktop");
#else
    return QStringLiteral("unknown");
#endif
}

QString BuildInfo::stateLabel()
{
    return modified() ? QStringLiteral("modified") : state();
}
