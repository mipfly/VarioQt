#ifndef CONNECTIVITYMANAGER_H
#define CONNECTIVITYMANAGER_H

#include <QObject>
#include <QTimer>
#include <QElapsedTimer>
#include <QFuture>
#include "LiveTracking.h"
#include "WiFiManager.h"

class ConnectivityManager : public QObject
{
    Q_OBJECT
    explicit ConnectivityManager(QObject *parent = nullptr);
    virtual ~ConnectivityManager() {}

public:
    static ConnectivityManager & instance()
    {
        static ConnectivityManager instance;
        return instance;
    }

    LiveTracking liveTracking;
signals:

public slots:

private slots:
    /* Force the radio on (start-up state persists across reboots) and begin
       monitoring. Deferred off the constructor so it never blocks start-up. */
    void startWifiPolicy();

    /* Periodic: once WiFi has been disconnected for five continuous minutes,
       take the radio down so it stops background-scanning. Re-arms — the user
       can wake it from the WiFi menu and it gets a fresh five minutes. */
    void checkWifiIdle();

private:
    /* NetworkManager auto-connects on its own — at start-up, and again whenever
       a known network comes back — so the profile in use is not necessarily one
       the user picked from the WiFi menu. Keep it pinned to its access point
       here as well, or the background scan that pinning suppresses would still
       be running on every link we did not open ourselves.

       Runs in a worker thread: pinning re-activates the profile, which blocks
       for seconds. Does nothing once the profile is already pinned. */
    void ensurePinnedToAccessPoint();

    WiFiManager   mWiFi;
    QFuture<void> mPinFuture;
    QTimer        mWifiIdleTimer;
    QElapsedTimer mDisconnectedSince;

    static const int WifiIdleCheckMs  = 60 * 1000;
    static const int WifiIdleLimitMs  = 5 * 60 * 1000;
};

#endif // NETSTATMANAGER_H
