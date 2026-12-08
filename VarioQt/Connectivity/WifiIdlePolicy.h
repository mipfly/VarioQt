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

#ifndef WIFIIDLEPOLICY_H
#define WIFIIDLEPOLICY_H

#include <QtGlobal>

/* When to take the radio down: five continuous minutes switched on without a
   connection. Time is passed in, in milliseconds from any monotonic origin. */
class WifiIdlePolicy
{
public:
    static const qint64 LimitMs = 5 * 60 * 1000;

    /* The user has just acted on the radio or a connection: full interval. */
    void restart(qint64 now) { mSince = now; }

    /* An observation of NetworkManager. True when the interval has run out. */
    bool expired(bool radioOn, bool connected, qint64 now)
    {
        if (!radioOn || connected) {
            mSince = -1;              // a later loss gets a full interval
            return false;
        }
        if (mSince < 0)
            mSince = now;
        return now - mSince >= LimitMs;
    }

private:
    qint64 mSince = -1;
};

#endif // WIFIIDLEPOLICY_H
