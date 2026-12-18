#include "ConnectivityManager.h"

#include <QtConcurrent/QtConcurrent>

ConnectivityManager::ConnectivityManager(QObject *parent)
    : QObject(parent)
{
    mWifiIdleTimer.setInterval(WifiIdleCheckMs);
    connect(&mWifiIdleTimer, &QTimer::timeout,
            &mWifiService, &WifiService::checkIdle);
    connect(&mWifiService, &WifiService::connectedObserved,
            this, &ConnectivityManager::ensurePinnedToAccessPoint);
}

void ConnectivityManager::applicationReady()
{
#ifndef VARIOQT_DESKTOP
    if (mWifiIdleTimer.isActive())
        return;

    // Every start-up tries the known networks again, even if the five minute
    // policy switched the radio off before (NetworkManager keeps that state).
    mWifiService.radioOnAtStart();
    mWifiIdleTimer.start();
#endif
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
