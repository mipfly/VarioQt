#include "ConnectivityManager.h"

#include <QtConcurrent/QtConcurrent>

/* On a tmpfs: absent after every boot. */
static const char *WifiReleasedMarker = "/run/onex/wifi-released";

ConnectivityManager::ConnectivityManager(QObject *parent)
    : QObject(parent),
      mWifiStartup([]() { return WiFiManager().setRadioEnabled(true).ok; },
                   QString::fromLatin1(WifiReleasedMarker))
{
    mWifiIdleTimer.setInterval(WifiIdleCheckMs);
    connect(&mWifiIdleTimer, &QTimer::timeout,
            this, &ConnectivityManager::checkWifiIdle);
}

void ConnectivityManager::applicationReady()
{
#ifndef VARIOQT_DESKTOP
    if (mWifiIdleTimer.isActive())
        return;

    // WiFi is on after every boot: NetworkManager keeps the radio's off-state
    // and the system holds it off until now. Turned on from a worker thread.
    mWifiStartup.applicationReady();
    mDisconnectedSince.start();
    mWifiIdleTimer.start();
#endif
}

void ConnectivityManager::checkWifiIdle()
{
    // Activation failed (NetworkManager unavailable, for instance): try again
    // from the worker thread, without querying anything from this one.
    if (mWifiStartup.pending()) {
        mWifiStartup.retry();
        mDisconnectedSince.restart();
        return;
    }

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
