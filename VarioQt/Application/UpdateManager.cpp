#include "UpdateManager.h"

#include "Connectivity/NetUtils.h"
#include "Connectivity/NetStatsManager.h"
#include "Application/VarioQSettings.h"
#include "Utils/PowerOffManager.h"

UpdateManager::UpdateManager(QObject *parent) : QObject(parent)
{
    mManager = new QNetworkAccessManager();
    connect(mManager,SIGNAL(finished(QNetworkReply*)),this,SLOT(managerFinished(QNetworkReply*)),Qt::UniqueConnection);
    connect(&NetStatsManager::instance().netStats,&NetStats::statusChanged,this,&UpdateManager::statusChanged);

    connect(&mUpdater,SIGNAL(grabUpdateResult(bool)),this,SLOT(updateGrabResult(bool)),Qt::UniqueConnection);
    connect(&mUpdater,SIGNAL(connectionStatusResult(bool)),this,SLOT(internetAvailable(bool)),Qt::UniqueConnection);

    mTimer.setInterval(1000);
    connect(&mTimer,SIGNAL(timeout()),this,SLOT(updateTimerEvent()));

    VarioQSettings settings;
    mLatestInstalled = settings.value("UpdateManager/latestInstalled","").toString();
}

UpdateManager::~UpdateManager()
{
    mManager->deleteLater();
}

void UpdateManager::forceUpdate()
{
    if (!PowerOffManager::instance().canRequest()) {
        emit newMessage(tr("Update unavailable"), tr("Flying or exiting"));
        return;
    }
    mForceUpdate = true;
    checkForUpdate();
}

void UpdateManager::update()
{
    if (!PowerOffManager::instance().canRequest()) {
        emit newMessage(tr("Update unavailable"), tr("Flying or exiting"));
        return;
    }
#ifdef VARIOQT_DESKTOP
    emit newMessage(tr("Update"), tr("Unavailable on desktop"));
#else
    mUpdater.setUpdateToBeta(false);
    emit newMessage(tr("INFO"),tr("Check Conn"));
    mUpdater.checkConnection();
#endif
}

void UpdateManager::setLatestInstalled(QString latest)
{
    VarioQSettings settings;
    mLatestInstalled = latest;
    settings.setValue("UpdateManager/latestInstalled",mLatestInstalled);

}

void UpdateManager::setLatestInstalled()
{
    setLatestInstalled(mLatestOnline);
}

void UpdateManager::checkForUpdate()
{
#ifdef VARIOQT_DESKTOP
    emit newMessage(tr("Update"), tr("Unavailable on desktop"));
#else
    QString url = NetUtils::host+"downloads/directUpdatesOneX/version.php";
    mRequest.setUrl(QUrl(url));
    mManager->get(mRequest);
#endif
}

void UpdateManager::statusChanged(NetStats::connectionStatus status)
{
    if(status == NetStats::InternetConnected)
    {
        if(mFirstNetAccess)
        {
            mFirstNetAccess = false;
            QTimer::singleShot(20000, [=](){
                checkForUpdate();
            });
        }
    }
}

void UpdateManager::managerFinished(QNetworkReply *reply)
{
    reply->deleteLater();
    if(reply->error() == QNetworkReply::NetworkError::NoError)
    {
        mLatestOnline = reply->readAll();
        qDebug()<<"latestInstalled"<<mLatestInstalled<<"latestOnline"<<mLatestOnline;

        if(mForceUpdate == true)
        {
            mForceUpdate = false;
            update();
            return;
        }

        if(mLatestOnline != mLatestInstalled)
        {
            emit newVersionAvailable();
        }
    }
    else
    {
        // The version check itself failed — no connection, a timed-out request,
        // or the server refusing the connection (e.g. rate-limiting / fail2ban).
        // Without this the update just stopped here with nothing on screen.
        qDebug() << "Update check failed:" << reply->errorString();

        if(mForceUpdate)
        {
            // Only surface it for a user-initiated update; the periodic
            // background check must not toast every time the server is briefly
            // unreachable. Reset the flag so a later successful check does not
            // start an update the user did not ask for.
            mForceUpdate = false;

            const QString msg = reply->error() == QNetworkReply::ConnectionRefusedError
                                    ? tr("Server busy")
                                    : tr("No connection");
            emit newMessage(tr("Update failed"), msg);
        }
    }
    reply->abort();
}

void UpdateManager::internetAvailable(bool connected)
{
    // Eligibility may have changed while the network request was in flight.
    if (!PowerOffManager::instance().canRequest()) {
        mTimer.stop();
        emit newMessage(tr("Update deferred"), tr("Flying or exiting"));
        return;
    }
    if(connected)
    {
        mTimer.start();
        emit newMessage(tr("INFO"),tr("Conn OK"));
        mUpdater.grabUpdateFiles();
    }
    else
    {
        emit newMessage(tr("ERROR"),tr("Not Connected"));
        mTimer.stop();
    }
}

void UpdateManager::updateGrabResult(bool scs)
{
    // Eligibility may have changed while the network request was in flight.
    if (!PowerOffManager::instance().canRequest()) {
        mTimer.stop();
        emit newMessage(tr("Update deferred"), tr("Flying or exiting"));
        return;
    }
    if(scs)
    {
        mUpdater.deploy();
        setLatestInstalled();
        emit success();
        mTimer.stop();
    }
    else
    {
        emit newMessage(tr("ERROR"),tr("Not Updated"));
        mTimer.stop();
    }
}

void UpdateManager::updateTimerEvent()
{
    mMarquee+=1;
    QString dots;
    if(mMarquee%3 == 0)dots=".";
    if(mMarquee%3 == 1)dots="..";
    if(mMarquee%3 == 2)dots="...";
    emit newMessage(tr("INFO"),tr("Downloading")+dots);
}
