#include "UpdateManager.h"

#include "Connectivity/NetUtils.h"
#include "Connectivity/NetStatsManager.h"

UpdateManager::UpdateManager(QObject *parent) : QObject(parent)
{
    mManager = new QNetworkAccessManager();
    connect(mManager,SIGNAL(finished(QNetworkReply*)),this,SLOT(managerFinished(QNetworkReply*)),Qt::UniqueConnection);
    connect(&NetStatsManager::instance().netStats,&NetStats::statusChanged,this,&UpdateManager::statusChanged);

    connect(&updater,SIGNAL(grabUpdateResult(bool)),this,SLOT(updateGrabResult(bool)),Qt::UniqueConnection);
    connect(&updater,SIGNAL(connectionStatusResult(bool)),this,SLOT(internetAvailable(bool)),Qt::UniqueConnection);

    timer.setInterval(1000);
    connect(&timer,SIGNAL(timeout()),this,SLOT(timerEvent()));

    QSettings settings;
    latestInstalled = settings.value("UpdateManager/latestInstalled","").toString();
}

void UpdateManager::update()
{
    updater.setUpdateToBeta(false);
    newMessage(tr("INFO"),tr("Check Conn"));
    updater.checkConnection();
}

void UpdateManager::setLatestInstalled(QString latest)
{
    QSettings settings;
    settings.setValue("UpdateManager/latestInstalled",latestInstalled);
    latestInstalled = latest;
}

void UpdateManager::setLatestInstalled()
{
    setLatestInstalled(latestOnline);
}

void UpdateManager::checkForUpdate()
{
    QString url = NetUtils::host+"downloads/directUpdates2/version.php";
    mRequest.setUrl(QUrl(url));
    mManager->get(mRequest);
}

void UpdateManager::statusChanged(NetStats::connectionStatus status)
{
    if(status == NetStats::InternetConnected)
    {
        if(firstNetAccess)
        {
            firstNetAccess = false;
            checkForUpdate();
        }
    }
}

void UpdateManager::managerFinished(QNetworkReply *reply)
{
    latestOnline = reply->readAll();
    if(latestOnline != latestInstalled)
    {
        emit newVersionAvailable();
    }
}

void UpdateManager::internetAvailable(bool connected)
{
    if(connected)
    {
        timer.start();
        emit newMessage(tr("INFO"),tr("Conn OK"));
        updater.grabUpdateFiles();
    }
    else
    {
        emit newMessage(tr("ERROR"),tr("Not Connected"));
        timer.stop();
    }
}

void UpdateManager::updateGrabResult(bool scs)
{
    if(scs)
    {
        updater.deploy();
        setLatestInstalled();
        emit success();
        timer.stop();
    }
    else
    {
        emit newMessage(tr("ERROR"),tr("Not Updated"));
        timer.stop();
    }
}

void UpdateManager::timerEvent()
{
    marquee+=1;
    QString dots;
    if(marquee%3 == 0)dots=".";
    if(marquee%3 == 1)dots="..";
    if(marquee%3 == 2)dots="...";
    emit newMessage(tr("INFO"),tr("Downloading")+dots);
}
