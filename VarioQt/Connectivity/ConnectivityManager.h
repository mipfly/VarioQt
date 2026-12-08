#ifndef CONNECTIVITYMANAGER_H
#define CONNECTIVITYMANAGER_H

#include <QObject>
#include <QTimer>
#include <QFuture>
#include "LiveTracking.h"
#include "WiFiManager.h"
#include "WifiService.h"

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

    /* All WiFi operations of the user interface go through this. */
    WifiService &wifi()  { return mWifiService; }
signals:

public slots:
    /* The event loop is running: begin monitoring. The radio is not touched:
       the system boots with it off and only the user turns it on. Repeated
       calls do nothing. */
    void applicationReady();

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
    WifiService   mWifiService;
    QFuture<void> mPinFuture;
    QTimer        mWifiIdleTimer;

    static const int WifiIdleCheckMs  = 60 * 1000;
};

#endif // NETSTATMANAGER_H
