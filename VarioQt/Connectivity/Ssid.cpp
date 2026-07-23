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

#include "Ssid.h"

Ssid::Ssid(const QString &name, bool connected, const QString &channel,
           const QString &security, int signalStrength)
    : mName(name),
      mChannel(channel),
      mSignal(signalStrength),
      mConnected(connected)
{
    // nmcli leaves the security field empty for an unencrypted network.
    if (!security.isEmpty())
        mSecurity = security;
}

QString Ssid::getName() const
{
    return mName;
}

QString Ssid::getChannel() const
{
    return mChannel;
}

QString Ssid::getSecurity() const
{
    return mSecurity;
}

int Ssid::getSignal() const
{
    return mSignal;
}

bool Ssid::isConnected() const
{
    return mConnected;
}

bool Ssid::isProtected() const
{
    return mSecurity.compare("Open", Qt::CaseInsensitive) != 0;
}

bool Ssid::isSaved() const
{
    return mSaved;
}

void Ssid::setSaved(bool saved)
{
    mSaved = saved;
}
