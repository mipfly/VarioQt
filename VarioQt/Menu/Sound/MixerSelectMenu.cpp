#include "MixerSelectMenu.h"
#include "Sound/SoundManager.h"
#include "Ui/Warning.h"
#include "Utils/FileList.h"

MixerSelectMenu::MixerSelectMenu(MenuListModel *parentMenu,
                   QObject *parent)
    : MenuListModel(parentMenu, parent)
{
    FileList mixerFileList("soundm");
    mixers = mixerFileList.files(false);
    connect(&updateManager,SIGNAL(grabUpdateResult(bool)),this,SLOT(updateGrabResult(bool)),Qt::UniqueConnection);
    connect(&updateManager,SIGNAL(connectionStatusResult(bool)),this,SLOT(internetAvailable(bool)),Qt::UniqueConnection);

    updateManager.setUserId(accountConnectionManager.accountId());
    updateManager.setUserKey(accountConnectionManager.accountKey());

    timer.setInterval(1000);
    connect(&timer,SIGNAL(timeout()),this,SLOT(timerEvent()));
    timer.start();
}

void MixerSelectMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

int MixerSelectMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return mixers.count()+2;
}

const QString MixerSelectMenu::captionForIndex(int index) const
{
    if(index==0)return QString(tr("Get mixers"));
    if(index-1 < mixers.count())
    {
        QString str = mixers[index-1];
        str.replace(QString(".txt"), QString(""));
        return str;
    }
    else
        return QString(tr("BACK"));
}

MenuListModel::MenuType MixerSelectMenu::typeForIndex(int index) const
{
    if (index == mixers.count()+1) {
        return Back;
    }
    return Choice;
}

void MixerSelectMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    if(index == 0)
    {
        generalMenuAction = MixerMenuSelectActionGet;
        updateManager.checkConnection();
        qDebug()<<"Check internet connection...";
        Warning::showWarning(tr("INFO"),tr("Check Conn"));
    }
    else if(index - 1 < mixers.count())
    {
        QString str = mixers[index - 1];
        SoundManager::instance().setConfigFile(str+".txt");
        Warning::showWarning(tr("INFO"),tr("Config saved"), 1);
    }
}

MenuListModel *MixerSelectMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString MixerSelectMenu::descAtIndex(int index) const
{
    Q_UNUSED ( index )
    return QString();
}

void MixerSelectMenu::internetAvailable(bool connected)
{
    if(connected)
    {
        if(generalMenuAction == MixerMenuSelectActionGet)
        {
            Warning::showWarning(tr("INFO"),tr("Conn OK"));
            updateManager.grabMixerUpdateFiles();
        }
    }
    else
    {
        Warning::showWarning(tr("ERROR"),tr("Not Connected"));
        generalMenuAction = MixerMenuSelectActionNothing;
    }
}

void MixerSelectMenu::updateGrabResult(bool success)
{
    if(success)
    {
        if(generalMenuAction == MixerMenuSelectActionGet)
        {
            updateManager.deployMixer();
            Warning::showWarning(tr("INFO"),tr("Success!"));
            emit dataChanged(QModelIndex(), QModelIndex());
        }
    }
    else
    {
        Warning::showWarning(tr("ERROR"),tr("Not Updated"));
    }
    generalMenuAction = MixerMenuSelectActionNothing;
}

void MixerSelectMenu::timerEvent()
{
    if(generalMenuAction == MixerMenuSelectActionGet)
    {
        marquee+=1;
        QString dots;
        if(marquee%3 == 0)dots=".";
        if(marquee%3 == 1)dots="..";
        if(marquee%3 == 2)dots="...";
        Warning::showWarning(tr("INFO"),tr("Downloading")+dots,2);
    }
}
