#ifndef NETSTATSMANAGER_H
#define NETSTATSMANAGER_H

#include <QObject>
#include <QTimer>

#include "NetStats.h"

class NetStatsManager : public QObject
{
    Q_OBJECT
    explicit NetStatsManager(QObject *parent = nullptr);
    virtual ~NetStatsManager() {}
    bool mFlying;
    QTimer mReconnectTimer;
public:
    static NetStatsManager & instance()
    {
        static NetStatsManager instance;
        return instance;
    }

    NetStats netStats;
signals:

public slots:

private slots:
    void reconnectBnep();
};

#endif // NETSTATMANAGER_H
