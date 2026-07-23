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

#ifndef SSID_H
#define SSID_H

#include <QString>

/* One WiFi network as reported by a scan. */
class Ssid
{

public:
    Ssid() = default;
    Ssid(const QString &name, bool connected, const QString &channel,
         const QString &security, int signalStrength);

    QString getName() const;
    QString getChannel() const;
    QString getSecurity() const;   // "Open" when the network is unencrypted
    int     getSignal() const;     // percent, 0..100

    bool    isConnected() const;
    bool    isProtected() const;

    /* True when NetworkManager already stores a password for this network, so
       connecting needs no keyboard. Filled in by WiFiManager::scan(). */
    bool    isSaved() const;
    void    setSaved(bool saved);

private:
    QString mName;
    QString mChannel;
    QString mSecurity = QStringLiteral("Open");
    int     mSignal = 0;
    bool    mConnected = false;
    bool    mSaved = false;
};

#endif // SSID_H
