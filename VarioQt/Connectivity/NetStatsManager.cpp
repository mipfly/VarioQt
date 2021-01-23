#include "NetStatsManager.h"
#include "Hardware/BTUtil.h"


NetStatsManager::NetStatsManager(QObject *parent) : QObject(parent)
{
    connect(&mReconnectTimer,&QTimer::timeout,this,&NetStatsManager::reconnectBnep);
    mReconnectTimer.start(60000);
}

void NetStatsManager::reconnectBnep()
{
    if(netStats.stats() == NetStats::NoConnection)
    {
        BTUtil::connectBnep();
    }
    netStats.checkStatus();
}
