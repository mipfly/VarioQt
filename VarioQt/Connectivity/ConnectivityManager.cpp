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

    mWifiService.refresh();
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
