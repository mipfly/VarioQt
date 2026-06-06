#include "Updater.h"

#include "Updater.h"
#include "QFuture"
#include <QtCore>
#include <QtConcurrent/QtConcurrent>
#include "NetUtils.h"
#include <QFileInfo>
#include <QFile>
//#include "utils/vario_common.h"

Updater::Updater()
{
    connect(&internetExistsWtcher,SIGNAL(finished()),this,SLOT(internetExistsFinished()),Qt::UniqueConnection);
    connect(&grabUpdateWatcher,SIGNAL(finished()),this,SLOT(grabUpdateFinished()),Qt::UniqueConnection);
}


void Updater::checkConnection()
{
    internetExistsFuture = QtConcurrent::run(NetUtils::internetExists);
    internetExistsWtcher.setFuture(internetExistsFuture);
}

void Updater::grabUpdateFiles()
{
    system("rm -r /mnt/mipfly/temp/update/*");
    if(updateToBeta == false)
    {
        grabUpdateFuture = QtConcurrent::run(NetUtils::wget,NetUtils::host + QString("downloads/directUpdatesOneX/update.zip"),QString("/mnt/mipfly/temp/update"));
    }
    else
    {
        grabUpdateFuture = QtConcurrent::run(NetUtils::wget,NetUtils::host + QString("downloads/directUpdatesBetaOneX/update.zip"),QString("/mnt/mipfly/temp/update"));
    }
    grabUpdateWatcher.setFuture(grabUpdateFuture);
}

void Updater::grabUiUpdateFiles()
{
    system("rm -r /mnt/mipfly/temp/update/*");
    QString downloadUrl = NetUtils::host + QString("ui/get?id=") + userId + QString("&key=") + userKey;
    grabUpdateFuture = QtConcurrent::run(NetUtils::wgetNamed,downloadUrl,QString("/mnt/mipfly/temp/update"));
    grabUpdateWatcher.setFuture(grabUpdateFuture);
}

void Updater::grabMixerUpdateFiles()
{
    system("rm -r /mnt/mipfly/temp/update/*");
    QString downloadUrl = NetUtils::host + QString("soundm/get?id=") + userId + QString("&key=") + userKey;
    grabUpdateFuture = QtConcurrent::run(NetUtils::wgetNamed,downloadUrl,QString("/mnt/mipfly/temp/update"));
    grabUpdateWatcher.setFuture(grabUpdateFuture);
}

void Updater::grabOsUpdateFiles()
{
    system("rm -r /mnt/mipfly/temp/update/*");
    grabUpdateFuture = QtConcurrent::run(NetUtils::wget,NetUtils::host + QString("downloads/directUpdates/qt5.8.tar.xz"),QString("/mnt/mipfly/temp/update"));
    grabUpdateWatcher.setFuture(grabUpdateFuture);
}

void Updater::deploy()
{
    system("pkill MipFlyLogger");
    system("unzip -o -qq /mnt/mipfly/temp/update/update.zip -d /mnt/mipfly/temp/update/");
    system("rm -r /mnt/mipfly/temp/update/update.zip");
    system("mv /mnt/mipfly/temp/update/VarioQt /mnt/mipfly/temp/update/VarioQt.upg");
    system("mv /mnt/mipfly/temp/update/xinitrc /etc/X11/xinit/");
    system("[ -f /mnt/mipfly/temp/update/S90varioqt ] && cp /mnt/mipfly/temp/update/S90varioqt /etc/init.d/S90varioqt && chmod +x /etc/init.d/S90varioqt");

    system("cp -r /mnt/mipfly/temp/update/* .");
    system("rm -r /mnt/mipfly/temp/update/*");
    system("sync");
}

void Updater::deployOs()
{
    system("tar xf /mnt/mipfly/temp/update/qt5.8.tar.xz -C /usr/local/");
    QFile f("/root/version.txt");
    f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate);
    f.write("V2.0.0");
}

void Updater::deployUi()
{
    system("unzip -o -qq /mnt/mipfly/temp/update/ui.zip -d /mnt/mipfly/temp/update/");
    //system("rm -r ./ui/*");
    system("rm -r /mnt/mipfly/temp/update/update.zip");
    system("rm -r /mnt/mipfly/temp/update/ui.zip");
    system("cp -r /mnt/mipfly/temp/update/* ./ui/");
    system("sync");
}

void Updater::deployMixer()
{
    system("unzip -o -qq /mnt/mipfly/temp/update/ui.zip -d /mnt/mipfly/temp/update/");
    //system("rm -r ./ui/*");
    system("rm -r /mnt/mipfly/temp/update/update.zip");
    system("rm -r /mnt/mipfly/temp/update/ui.zip");
    system("cp -r /mnt/mipfly/temp/update/* ./soundm/");
    system("sync");
}

void Updater::internetExistsFinished()
{
    if(internetExistsFuture.result() == true)
        emit connectionStatusResult(true);
    else
        emit connectionStatusResult(false);
}

void Updater::grabUpdateFinished()
{
    QFileInfo updateFile("/mnt/mipfly/temp/update/update.zip");
    QFileInfo updateOsFile("/mnt/mipfly/temp/update/qt5.8.tar.xz");
    QFileInfo updateUiFile("/mnt/mipfly/temp/update/ui.zip");
    if((updateFile.exists() && updateFile.isFile())
            || (updateOsFile.exists() && updateOsFile.isFile())
            || (updateUiFile.exists() && updateUiFile.isFile()))
    {
        emit grabUpdateResult(true);
    }
    else
    {
        emit grabUpdateResult(false);
    }
}

void Updater::setUserId(const QString &value)
{
    userId = value;
}

void Updater::setUserKey(const QString &value)
{
    userKey = value;
}

bool Updater::getUpdateToBeta() const
{
    return updateToBeta;
}

void Updater::setUpdateToBeta(bool value)
{
    updateToBeta = value;
}
