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

#ifndef BUILDINFO_H
#define BUILDINFO_H

#include <QString>

/* Identification of the build that is running (BUILD-ID).

   Everything here is a constant embedded at build time by build/buildinfo.sh; nothing
   is looked up at run time and no Git is needed on the instrument. A value that could
   not be established reads "unknown" — it is never guessed. The semantic version is
   still Version::VarioQTVersion(). */
class BuildInfo
{
public:
    static QString commit();       // full 40-hex commit id, or "unknown"
    static QString commitShort();  // first 7 characters, or "unknown"
    static QString state();        // "clean", "dirty", "archive" (unverifiable) or "unknown"
    static bool    modified();     // true only for "dirty"
    static QString date();         // UTC, YYYY-MM-DD, or "unknown"
    static QString time();         // UTC, HH:MM:SS, or "unknown"
    static QString dateTimeUtc();  // "YYYY-MM-DD HH:MM:SS UTC", or "unknown"
    static QString platform();     // "OneX ARM", "Desktop", "Simulator"
    static QString stateLabel();   // pilot-facing: "clean", "modified", "archive", "unknown"
};

#endif // BUILDINFO_H
