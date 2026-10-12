#include "ConnectivityManager.h"

#include <QtConcurrent/QtConcurrent>

ConnectivityManager::ConnectivityManager(QObject *parent) : QObject(parent)
{
    mWifiIdleTimer.setInterval(WifiIdleCheckMs);
    connect(&mWifiIdleTimer, &QTimer::timeout,
            this, &ConnectivityManager::checkWifiIdle);

    // Run the start-up bring-up once the event loop is going, so the blocking
    // nmcli call never delays boot. (This ctor runs before QApplication::exec.)
#ifndef VARIOQT_DESKTOP
    QTimer::singleShot(2000, this, &ConnectivityManager::startWifiPolicy);
#endif
}

void ConnectivityManager::startWifiPolicy()
{
    // WiFi is always on at start-up: the radio's off-state persists across
    // reboots (rfkill), so a previous power-save shutdown would otherwise leave
    // it down. Turn it on, then start the idle monitor with a fresh window.
    mWiFi.setRadioEnabled(true);
    mDisconnectedSince.start();
    mWifiIdleTimer.start();
}

void ConnectivityManager::checkWifiIdle()
{
    // Connected, or already off: keep the window reset so a later disconnect —
    // or the user waking the radio from the menu — always gets a full 5 minutes.
    if (mWiFi.connected() || !mWiFi.radioEnabled()) {
        mDisconnectedSince.restart();
        if (mWiFi.connected())
            ensurePinnedToAccessPoint();
        return;
    }

    // Radio on but no connection: after 5 continuous minutes, take it down.
    // A WiFi that finds no known network scans forever, and this module has no
    // powersave, so that is a steady drain for no benefit. The combo WiFi/BT
    // chip stays powered — only the WiFi radio goes down.
    if (mDisconnectedSince.hasExpired(WifiIdleLimitMs)) {
        mWiFi.setRadioEnabled(false);
        mDisconnectedSince.restart();
    }
}

void ConnectivityManager::ensurePinnedToAccessPoint()
{
    if (mPinFuture.isRunning())
        return;

    mPinFuture = QtConcurrent::run([this]() {
        const QString profile = mWiFi.activeProfile();
        if (!profile.isEmpty())
            mWiFi.pinToAccessPoint(profile);
    });
}
