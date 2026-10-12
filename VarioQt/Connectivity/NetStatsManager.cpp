#include "NetStatsManager.h"

#include <QtConcurrent/QtConcurrent>

NetStatsManager::NetStatsManager(QObject *parent) : QObject(parent)
{
    connect(&mReconnectTimer,&QTimer::timeout,this,&NetStatsManager::reconnectBnep);
#ifndef VARIOQT_DESKTOP
    mReconnectTimer.start(60000);

    // The NetworkManager rule and profile the tethering link relies on. nmcli
    // blocks, and this constructor runs before the event loop, so defer it to
    // a worker once start-up is over.
    QTimer::singleShot(5000, []() {
        QtConcurrent::run(BnepTether::prepareNetworkManager);
    });
#endif
}

void NetStatsManager::reconnectBnep()
{
    if(netStats.stats() == NetStats::NoConnection)
    {
        mTether.connectAny();
    }
    netStats.checkStatus();
}
