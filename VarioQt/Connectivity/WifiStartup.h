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

#ifndef WIFISTARTUP_H
#define WIFISTARTUP_H

#include <QFuture>
#include <QFutureWatcher>
#include <QObject>
#include <QString>
#include <functional>

/* Deferred WiFi activation. The system keeps the radio off while it boots; the
   application turns it on once, after it reports that it is ready.

   The marker lives on a tmpfs, so it separates the first start of a boot from a
   later restart of the process. Once it exists the radio is left as it is,
   which preserves an "off" chosen at run time. Nothing here survives a reboot.

   There is deliberately no timeout: an application that never becomes ready
   never turns the radio on. */
class WifiStartup : public QObject
{
    Q_OBJECT

public:
    /* Runs in a worker thread; returns true once the radio is on. */
    typedef std::function<bool()> RadioOn;

    WifiStartup(const RadioOn &radioOn, const QString &markerPath, QObject *parent = nullptr);

    /* Only the first call does anything. Returns without waiting. */
    void applicationReady();

    /* Ready, but the radio has not been turned on yet this boot. */
    bool pending() const;

    /* Try again after a failed activation; no effect unless pending(). */
    void retry();

    /* Wait for an activation in flight, so that a command the user gives next
       is the last one NetworkManager receives. */
    void settle();

    /* The radio state has been decided for this boot: leave it alone from now. */
    void release();

private slots:
    void activationFinished();

private:
    void activate();
    bool released() const;

    const RadioOn        mRadioOn;
    const QString        mMarkerPath;
    QFuture<bool>        mFuture;
    QFutureWatcher<bool> mWatcher;
    bool                 mReady = false;
    bool                 mReleased = false;   // holds even if the marker cannot be written
};

#endif // WIFISTARTUP_H
