#ifndef NETSTATSMANAGER_H
#define NETSTATSMANAGER_H

#include <QObject>
#include <QTimer>

#include "NetStats.h"
#include "BnepTether.h"

class NetStatsManager : public QObject
{
    Q_OBJECT
    explicit NetStatsManager(QObject *parent = nullptr);
    virtual ~NetStatsManager() {}
    bool mFlying;
    QTimer mReconnectTimer;
    BnepTether mTether;
public:
    static NetStatsManager & instance()
    {
        static NetStatsManager instance;
        return instance;
    }

    NetStats netStats;

    /* Bluetooth tethering fallback: tried from reconnectBnep() whenever there
       is no connection, and on demand from the Bluetooth menu. */
    BnepTether &tether() { return mTether; }
signals:

public slots:

private slots:
    void reconnectBnep();
};

#endif // NETSTATMANAGER_H
