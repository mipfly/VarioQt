#ifndef CONNECTIVITYMANAGER_H
#define CONNECTIVITYMANAGER_H

#include <QObject>
#include "LiveTracking.h"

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
};

#endif // NETSTATMANAGER_H
