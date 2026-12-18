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

#ifndef WIFISERVICE_H
#define WIFISERVICE_H

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QString>
#include <QThreadPool>
#include <atomic>
#include <functional>
#include <memory>

#include "Connectivity/Ssid.h"
#include "Connectivity/WiFiManager.h"
#include "Connectivity/WifiIdlePolicy.h"

/* How long to wait for the interface after the radio is switched on. */
struct WifiTiming
{
    int readyTimeoutMs = 15000;
    int readyPollMs    = 500;
    int scanAttempts   = 3;
    int scanRetryMs    = 2000;
};

/* Every WiFi operation of the application, off the GUI thread.

   The radio is switched on at application start (radioOnAtStart) and by the
   user (setRadio); the five minute policy switches it off when nothing
   connects. State always comes from NetworkManager.

   One instance outlives the menus, so an operation started from a menu that is
   gone still completes, and a new one waits its turn instead of overlapping it.
   Menus only listen to the signals, which Qt disconnects with them. Switching
   the radio is the exception to waiting: it is accepted at any time, and what
   was started before it no longer reports anything. */
class WifiService : public QObject
{
    Q_OBJECT

public:
    enum class Activity { Idle, TurningOn, TurningOff, Scanning, Connecting, Disconnecting };
    enum class ScanState { NotScanned, Succeeded, Failed };

    struct State
    {
        bool        known = false;     // NetworkManager answered
        bool        adapter = false;
        bool        radio = false;
        QList<Ssid> networks;          // in the order they first appeared
    };

    typedef std::function<qint64()> Clock;

    explicit WifiService(QObject *parent = nullptr);
    WifiService(const Clock &clock, const WifiTiming &timing, QObject *parent = nullptr);
    ~WifiService();

    const State &state() const     { return mState; }
    Activity     activity() const  { return mActivity; }
    ScanState    scanState() const { return mScanState; }

    /* Read the states and the cached network list. Never sweeps the band. */
    void refresh();

    /* User operations. False when another one is still running. */
    bool scan();
    bool connectSaved(const QString &ssid);
    bool connectWithPassword(const QString &ssid, const QString &password);
    bool disconnectFrom(const QString &ssid);
    bool forget(const QString &ssid);

    /* Accepted even during another operation. False only when that same switch
       is already under way. */
    bool setRadio(bool on);

    /* Application start: switch the radio on, so that every start-up tries the
       known networks again. Not a user action: nothing is reported, and the
       five minute policy below switches it off again when nothing connects. */
    void radioOnAtStart();

    /* Periodic: apply the five minute policy. While the radio is on but not
       connected, also reconnect a saved network that moved to another access
       point (see WiFiManager::reconnectMovedNetwork). */
    void checkIdle();

    /* The application is quitting: stop nmcli and wait for the workers. */
    void shutdown();

signals:
    void changed();
    /* A user operation ended. Empty message: nothing needs to be said. */
    void finished(const QString &message);
    /* The periodic check found an active connection. */
    void connectedObserved();

private:
    typedef std::shared_ptr<std::atomic<unsigned>> Generation;

    bool operate(Activity activity, const std::function<WiFiManager::Result()> &work);
    void switchRadio(bool on, bool byUser);
    void scanAfter(bool waitForInterface, const QString &okMessage);

    Clock            mClock;
    const WifiTiming mTiming;
    QElapsedTimer    mElapsed;
    WifiIdlePolicy   mIdle;

    State     mState;
    Activity  mActivity = Activity::Idle;
    ScanState mScanState = ScanState::NotScanned;

    /* Bumped by every radio switch; results of older requests are dropped. */
    Generation mGeneration;

    bool mRefreshPending = false;
    bool mIdlePending = false;

    /* One thread each: switches stay in order, operations never overlap, and a
       slow operation does not hold back either of the other two. */
    QThreadPool mRadioPool;
    QThreadPool mOperationPool;
    QThreadPool mQueryPool;
};

#endif // WIFISERVICE_H
