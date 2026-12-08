#ifndef CONNECTIVITYMANAGER_H
#define CONNECTIVITYMANAGER_H

#include <QObject>
#include <QTimer>
#include <QElapsedTimer>
#include <QFuture>
#include "LiveTracking.h"
#include "WiFiManager.h"
#include "WifiStartup.h"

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

    /* Call around a radio switch made by the user, so that deferred activation
       neither overrides it nor undoes it after a restart of the application. */
    void settleWifiStartup()  { mWifiStartup.settle(); }
    void wifiRadioChosen()    { mWifiStartup.release(); }
signals:

public slots:
    /* The instrument is initialised and the event loop is running: turn WiFi on
       (first start of this boot only) and begin monitoring. Repeated calls do
       nothing. It does not mean that a first frame has reached the display. */
    void applicationReady();

private slots:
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
    WifiStartup   mWifiStartup;
    QFuture<void> mPinFuture;
    QTimer        mWifiIdleTimer;
    QElapsedTimer mDisconnectedSince;

    static const int WifiIdleCheckMs  = 60 * 1000;
    static const int WifiIdleLimitMs  = 5 * 60 * 1000;
};

#endif // NETSTATMANAGER_H
