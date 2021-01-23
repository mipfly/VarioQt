#include "NetStatsManager.h"
#include "Hardware/BTUtil.h"

#include <QtConcurrent/QtConcurrent>

NetStatsManager::NetStatsManager(QObject *parent) : QObject(parent)
{
    connect(&mReconnectTimer,&QTimer::timeout,this,&NetStatsManager::reconnectBnep);
    mReconnectTimer.start(60000);
}

void NetStatsManager::reconnectBnep()
{
    if(netStats.stats() == NetStats::NoConnection)
    {
        QtConcurrent::run(BTUtil::connectBnep);
    }
    netStats.checkStatus();
}
