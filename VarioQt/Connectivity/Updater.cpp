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
#ifdef VARIOQT_DESKTOP
    qWarning() << "Target updates unavailable on desktop";
    emit grabUpdateResult(false);
#else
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
#endif
}

void Updater::grabUiUpdateFiles()
{
#ifdef VARIOQT_DESKTOP
    qWarning() << "Target updates unavailable on desktop";
    emit grabUpdateResult(false);
#else
    system("rm -r /mnt/mipfly/temp/update/*");
    QString downloadUrl = NetUtils::host + QString("ui/get?id=") + userId + QString("&key=") + userKey;
    grabUpdateFuture = QtConcurrent::run(NetUtils::wgetNamed,downloadUrl,QString("/mnt/mipfly/temp/update"));
    grabUpdateWatcher.setFuture(grabUpdateFuture);
#endif
}

void Updater::grabMixerUpdateFiles()
{
#ifdef VARIOQT_DESKTOP
    qWarning() << "Target updates unavailable on desktop";
    emit grabUpdateResult(false);
#else
    system("rm -r /mnt/mipfly/temp/update/*");
    QString downloadUrl = NetUtils::host + QString("soundm/get?id=") + userId + QString("&key=") + userKey;
    grabUpdateFuture = QtConcurrent::run(NetUtils::wgetNamed,downloadUrl,QString("/mnt/mipfly/temp/update"));
    grabUpdateWatcher.setFuture(grabUpdateFuture);
#endif
}

void Updater::grabOsUpdateFiles()
{
#ifdef VARIOQT_DESKTOP
    qWarning() << "Target updates unavailable on desktop";
    emit grabUpdateResult(false);
#else
    system("rm -r /mnt/mipfly/temp/update/*");
    grabUpdateFuture = QtConcurrent::run(NetUtils::wget,NetUtils::host + QString("downloads/directUpdates/qt5.8.tar.xz"),QString("/mnt/mipfly/temp/update"));
    grabUpdateWatcher.setFuture(grabUpdateFuture);
#endif
}

void Updater::deploy()
{
#ifdef VARIOQT_DESKTOP
    qWarning() << "Target deployment unavailable on desktop";
#else
    system("pkill MipFlyLogger");
    system("unzip -o -qq /mnt/mipfly/temp/update/update.zip -d /mnt/mipfly/temp/update/");
    system("rm -r /mnt/mipfly/temp/update/update.zip");
    system("mv /mnt/mipfly/temp/update/VarioQt /mnt/mipfly/temp/update/VarioQt.upg");
    system("mv /mnt/mipfly/temp/update/xinitrc /etc/X11/xinit/");
    // Stage an init-script update on the data partition instead of writing the
    // rootfs from here. S90varioqt installs it at the next boot, after checking
    // that it parses and is not truncated, and only if it actually differs — and
    // it does so by rename, which is the only safe way to replace a script that
    // is running. Copying over the live file from here risked leaving the
    // running shell reading half of the old text and half of the new.
    system("[ -f /mnt/mipfly/temp/update/S90varioqt ] && mv /mnt/mipfly/temp/update/S90varioqt /mnt/mipfly/S90varioqt.upg");

    /* Compatibility: an instrument may still be running a script from before the
       staging mechanism existed, which would ignore S90varioqt.upg for ever and
       silently never update itself again. Detect that here and install it from
       the application instead — using the same rules the new script applies:
       validate, skip when identical, and replace by rename so the running
       script's shell keeps reading the old inode rather than a half-written one. */
    system("S=/mnt/mipfly/S90varioqt.upg; T=/etc/init.d/S90varioqt;"
           "if [ -f \"$S\" ] && ! grep -q install_script_upgrade \"$T\" 2>/dev/null; then"
           "  if sh -n \"$S\" 2>/dev/null && tail -n 1 \"$S\" | grep -q 'END OF S90varioqt'; then"
           "    if cmp -s \"$S\" \"$T\"; then"
           "      rm -f \"$S\";"
           "    else"
           "      cp \"$T\" /etc/S90varioqt.prev;"
           "      cp \"$S\" /etc/.S90varioqt.new && chmod 755 /etc/.S90varioqt.new && sync &&"
           "        mv -f /etc/.S90varioqt.new \"$T\" && sync && rm -f \"$S\";"
           "    fi;"
           "  else"
           "    mv -f \"$S\" /mnt/mipfly/S90varioqt.rejected;"
           "  fi;"
           "fi; sync");

    system("cp -r /mnt/mipfly/temp/update/* .");
    system("rm -r /mnt/mipfly/temp/update/*");
    system("sync");
#endif
}

void Updater::deployOs()
{
#ifdef VARIOQT_DESKTOP
    qWarning() << "Target deployment unavailable on desktop";
#else
    system("tar xf /mnt/mipfly/temp/update/qt5.8.tar.xz -C /usr/local/");
    QFile f("/root/version.txt");
    f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate);
    f.write("V2.0.0");
#endif
}

void Updater::deployUi()
{
#ifdef VARIOQT_DESKTOP
    qWarning() << "Target deployment unavailable on desktop";
#else
    system("unzip -o -qq /mnt/mipfly/temp/update/ui.zip -d /mnt/mipfly/temp/update/");
    //system("rm -r ./ui/*");
    system("rm -r /mnt/mipfly/temp/update/update.zip");
    system("rm -r /mnt/mipfly/temp/update/ui.zip");
    system("cp -r /mnt/mipfly/temp/update/* ./ui/");
    system("sync");
#endif
}

void Updater::deployMixer()
{
#ifdef VARIOQT_DESKTOP
    qWarning() << "Target deployment unavailable on desktop";
#else
    system("unzip -o -qq /mnt/mipfly/temp/update/ui.zip -d /mnt/mipfly/temp/update/");
    //system("rm -r ./ui/*");
    system("rm -r /mnt/mipfly/temp/update/update.zip");
    system("rm -r /mnt/mipfly/temp/update/ui.zip");
    system("cp -r /mnt/mipfly/temp/update/* ./soundm/");
    system("sync");
#endif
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
