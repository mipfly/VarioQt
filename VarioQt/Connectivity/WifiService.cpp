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

#include "WifiService.h"

#include <QCoreApplication>
#include <QFutureWatcher>
#include <QThread>
#include <QtConcurrent/QtConcurrent>

namespace {

struct Reading
{
    bool        radioKnown = false;
    bool        radio = false;
    bool        adapterKnown = false;
    bool        adapter = false;
    bool        listed = false;
    QList<Ssid> networks;
};

struct Switched
{
    WiFiManager::Result result;
    bool                known = false;
    bool                radio = false;
};

struct Sweep
{
    bool        ok = false;
    QList<Ssid> networks;
};

struct Link
{
    bool known = false;
    bool radio = false;
    bool connected = false;
};

template <typename T>
void launch(QObject *owner, QThreadPool &pool, const std::function<T()> &work,
            const std::function<void(const T &)> &done)
{
    QFutureWatcher<T> *watcher = new QFutureWatcher<T>(owner);
    QObject::connect(watcher, &QFutureWatcherBase::finished, owner, [watcher, done]() {
        watcher->deleteLater();
        done(watcher->result());
    });
    watcher->setFuture(QtConcurrent::run(&pool, work));
}

bool interfaceReady(const QString &state)
{
    return !state.isEmpty() && !state.startsWith("unavailable") && !state.startsWith("unmanaged");
}

/* Sleeps in short steps; false once the request has been superseded. */
bool pause(int ms, const std::atomic<unsigned> &generation, unsigned mine)
{
    for (int left = ms; left > 0 && generation == mine && !WiFiManager::aborting(); left -= 50)
        QThread::msleep(static_cast<unsigned long>(qMin(left, 50)));

    return generation == mine && !WiFiManager::aborting();
}

/* Keep rows where the user last saw them; new networks go to the end. */
QList<Ssid> keepOrder(const QList<Ssid> &shown, QList<Ssid> fresh)
{
    QList<Ssid> result;

    for (const Ssid &old : shown) {
        for (int i = 0; i < fresh.size(); ++i) {
            if (fresh[i].getName() == old.getName()) {
                result.append(fresh.takeAt(i));
                break;
            }
        }
    }
    result.append(fresh);

    return result;
}

} // namespace

WifiService::WifiService(QObject *parent)
    : WifiService(Clock(), WifiTiming(), parent)
{
}

WifiService::WifiService(const Clock &clock, const WifiTiming &timing, QObject *parent)
    : QObject(parent),
      mClock(clock),
      mTiming(timing),
      mGeneration(std::make_shared<std::atomic<unsigned>>(0))
{
    mElapsed.start();
    if (!mClock)
        mClock = [this]() { return mElapsed.elapsed(); };

    mRadioPool.setMaxThreadCount(1);
    mOperationPool.setMaxThreadCount(1);
    mQueryPool.setMaxThreadCount(1);

    if (QCoreApplication::instance())
        connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit,
                this, &WifiService::shutdown);
}

WifiService::~WifiService()
{
    shutdown();
}

void WifiService::shutdown()
{
    ++*mGeneration;
    WiFiManager::abortCommands();
    mRadioPool.waitForDone();
    mOperationPool.waitForDone();
    mQueryPool.waitForDone();
}

void WifiService::refresh()
{
    if (mRefreshPending)
        return;                  // an unresponsive NetworkManager must not pile up
    mRefreshPending = true;

    const unsigned mine = *mGeneration;

    launch<Reading>(this, mQueryPool, []() {
        const WiFiManager wifi;
        Reading r;
        r.radio = wifi.radioEnabled(&r.radioKnown);
        if (!r.radioKnown)
            return r;
        r.adapter = !wifi.deviceState(&r.adapterKnown).isEmpty();
        if (r.radio)
            r.networks = wifi.scan(false, &r.listed);
        return r;
    }, [this, mine](const Reading &r) {
        mRefreshPending = false;
        if (mine != *mGeneration ||
            mActivity == Activity::TurningOn || mActivity == Activity::TurningOff) {
            return;
        }

        mState.known = r.radioKnown;
        if (r.radioKnown) {
            mState.radio = r.radio;
            if (r.adapterKnown)
                mState.adapter = r.adapter;
        }
        if (!r.radioKnown || !r.radio)
            mState.networks.clear();
        else if (r.listed && mActivity != Activity::Scanning)
            mState.networks = keepOrder(mState.networks, r.networks);

        for (const Ssid &network : mState.networks) {
            if (network.isConnected())
                mIdle.expired(true, true, mClock());
        }
        emit changed();
    });
}

bool WifiService::scan()
{
    if (mActivity != Activity::Idle)
        return false;

    mActivity = Activity::Scanning;
    emit changed();
    scanAfter(false, QString());

    return true;
}

void WifiService::scanAfter(bool waitForInterface, const QString &okMessage)
{
    const unsigned   mine = *mGeneration;
    const Generation generation = mGeneration;
    const WifiTiming timing = mTiming;

    launch<Sweep>(this, mOperationPool, [waitForInterface, mine, generation, timing]() {
        const WiFiManager wifi;
        Sweep sweep;

        if (waitForInterface) {
            QElapsedTimer waited;
            waited.start();
            while (*generation == mine && !interfaceReady(wifi.deviceState())) {
                if (waited.elapsed() >= timing.readyTimeoutMs ||
                    !pause(timing.readyPollMs, *generation, mine))
                    break;
            }
        }

        for (int attempt = 0; attempt < timing.scanAttempts && *generation == mine; ++attempt) {
            if (attempt > 0 && !pause(timing.scanRetryMs, *generation, mine))
                break;
            // A sweep refused by a not-yet-ready interface is worth repeating.
            sweep.networks = wifi.scan(true, &sweep.ok);
            if (sweep.ok)
                break;
        }
        return sweep;
    }, [this, mine, okMessage](const Sweep &sweep) {
        if (mine != *mGeneration)
            return;

        mActivity = Activity::Idle;
        mScanState = sweep.ok ? ScanState::Succeeded : ScanState::Failed;
        if (sweep.ok)
            mState.networks = sweep.networks;
        emit changed();

        if (!sweep.ok)
            emit finished(tr("Scan failed"));
        else if (sweep.networks.isEmpty())
            emit finished(tr("No networks"));
        else
            emit finished(okMessage);
    });
}

void WifiService::radioOnAtStart()
{
    if (mActivity == Activity::TurningOn)
        return;

    switchRadio(true, false);
}

bool WifiService::setRadio(bool on)
{
    if (mActivity == (on ? Activity::TurningOn : Activity::TurningOff))
        return false;

    switchRadio(on, true);

    return true;
}

void WifiService::switchRadio(bool on, bool byUser)
{
    const unsigned mine = ++*mGeneration;

    mActivity = on ? Activity::TurningOn : Activity::TurningOff;
    mScanState = ScanState::NotScanned;
    mState.networks.clear();
    emit changed();

    launch<Switched>(this, mRadioPool, [on]() {
        const WiFiManager wifi;
        Switched s;
        s.result = wifi.setRadioEnabled(on);
        s.radio = wifi.radioEnabled(&s.known);
        return s;
    }, [this, mine, on, byUser](const Switched &s) {
        if (mine != *mGeneration)
            return;

        mState.known = s.known;
        if (s.known)
            mState.radio = s.radio;
        mIdle.restart(mClock());

        if (on && s.result.ok) {
            mActivity = Activity::Scanning;
            emit changed();
            scanAfter(true, s.result.message);
            return;
        }

        mActivity = Activity::Idle;
        emit changed();
        if (byUser)
            emit finished(s.result.message);
    });
}

bool WifiService::operate(Activity activity, const std::function<WiFiManager::Result()> &work)
{
    if (mActivity != Activity::Idle)
        return false;

    mActivity = activity;
    mIdle.restart(mClock());
    emit changed();

    const unsigned mine = *mGeneration;

    launch<WiFiManager::Result>(this, mOperationPool, work,
                                [this, mine](const WiFiManager::Result &result) {
        if (mine != *mGeneration)
            return;

        mActivity = Activity::Idle;
        mIdle.restart(mClock());
        emit changed();
        emit finished(result.message);
        refresh();
    });

    return true;
}

bool WifiService::connectSaved(const QString &ssid)
{
    return operate(Activity::Connecting, [ssid]() { return WiFiManager().connectSaved(ssid); });
}

bool WifiService::connectWithPassword(const QString &ssid, const QString &password)
{
    return operate(Activity::Connecting, [ssid, password]() {
        return WiFiManager().connectWithPassword(ssid, password);
    });
}

bool WifiService::disconnectFrom(const QString &ssid)
{
    return operate(Activity::Disconnecting, [ssid]() { return WiFiManager().disconnect(ssid); });
}

bool WifiService::forget(const QString &ssid)
{
    return operate(Activity::Disconnecting, [ssid]() { return WiFiManager().forget(ssid); });
}

void WifiService::checkIdle()
{
    // A user operation in progress is not an idle radio.
    if (mIdlePending || mActivity != Activity::Idle)
        return;
    mIdlePending = true;

    const unsigned mine = *mGeneration;

    launch<Link>(this, mQueryPool, []() {
        const WiFiManager wifi;
        Link link;
        link.radio = wifi.radioEnabled(&link.known);
        if (link.known && link.radio)
            link.connected = wifi.connected();
        return link;
    }, [this, mine](const Link &link) {
        mIdlePending = false;
        // No answer says nothing about the link: never switch off on a guess.
        if (mine != *mGeneration || mActivity != Activity::Idle || !link.known)
            return;

        const bool expired = mIdle.expired(link.radio, link.connected, mClock());
        if (link.connected)
            emit connectedObserved();
        // A WiFi that finds no known network scans forever, and this module has
        // no powersave. The combo chip stays powered for Bluetooth.
        if (expired) {
            switchRadio(false, false);
            return;
        }

        // On but not connected: a saved network may be back on another access
        // point. A failed attempt does not restart the five minute interval.
        if (link.radio && !link.connected && mActivity == Activity::Idle) {
            mActivity = Activity::Connecting;
            emit changed();
            const unsigned gen = *mGeneration;
            launch<WiFiManager::Result>(this, mOperationPool, []() {
                return WiFiManager().reconnectMovedNetwork();
            }, [this, gen](const WiFiManager::Result &result) {
                if (gen != *mGeneration)
                    return;
                mActivity = Activity::Idle;
                if (result.ok)
                    mIdle.restart(mClock());
                emit changed();
                refresh();
            });
        }
    });
}
