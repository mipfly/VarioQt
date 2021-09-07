#ifndef UPDATEMANAGER_H
#define UPDATEMANAGER_H

#include <QtNetwork>
#include <QObject>
#include <QTimer>

#include "Connectivity/NetStats.h"
#include "Connectivity/Updater.h"

class UpdateManager : public QObject
{
    Q_OBJECT
    explicit UpdateManager(QObject *parent = nullptr);
    virtual ~UpdateManager();
public:
    static UpdateManager & instance()
    {
        static UpdateManager instance;
        return instance;
    }

    void update();
    void setLatestInstalled();

    void forceUpdate();
private:
    void setLatestInstalled(QString latest);
    QNetworkAccessManager *mManager;
    QNetworkRequest mRequest;

    QString mLatestInstalled;
    QString mLatestOnline;
    void checkForUpdate();

    bool mFirstNetAccess = true;
    bool mForceUpdate = false;

    Updater mUpdater;
    int mMarquee=0;

    QTimer mTimer;
    QTimer mSingleShotTimer;

signals:
    void success();
    void newVersionAvailable();
    void newMessage(QString caption, QString msg);

public slots:
    void statusChanged(NetStats::connectionStatus status);

private slots:
    void managerFinished(QNetworkReply *reply);
    void internetAvailable(bool connected);
    void updateGrabResult(bool scs);
    void updateTimerEvent();
};

#endif // UPDATEMANAGER_H
