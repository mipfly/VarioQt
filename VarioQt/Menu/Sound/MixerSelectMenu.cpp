#include "MixerSelectMenu.h"
#include "Sound/SoundManager.h"
#include "Ui/Warning.h"
#include "Utils/FileList.h"

MixerSelectMenu::MixerSelectMenu(MenuListModel *parentMenu,
                   QObject *parent)
    : MenuListModel(parentMenu, parent)
{
    FileList mixerFileList("soundm");
    mMixers = mixerFileList.files(false);
    connect(&mUpdater,SIGNAL(grabUpdateResult(bool)),this,SLOT(updateGrabResult(bool)),Qt::UniqueConnection);
    connect(&mUpdater,SIGNAL(connectionStatusResult(bool)),this,SLOT(internetAvailable(bool)),Qt::UniqueConnection);

    mUpdater.setUserId(mAccountConnectionManager.accountId());
    mUpdater.setUserKey(mAccountConnectionManager.accountKey());

    mTimer.setInterval(1000);
    connect(&mTimer,SIGNAL(timeout()),this,SLOT(updateTimerEvent()));
    mTimer.start();
}

void MixerSelectMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

int MixerSelectMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return mMixers.count()+2;
}

const QString MixerSelectMenu::captionForIndex(int index) const
{
    if(index==0)return QString(tr("Get mixers"));
    if(index-1 < mMixers.count())
    {
        QString str = mMixers[index-1];
        if(str+".txt" == SoundManager::instance().configFile())
        {
            str = ">" + str;
        }
        return str;
    }
    else
        return QString(tr("Back"));
}

MenuListModel::MenuType MixerSelectMenu::typeForIndex(int index) const
{
    if (index == mMixers.count()+1) {
        return Back;
    }
    return Choice;
}

void MixerSelectMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    if(index == 0)
    {
        mGeneralMenuAction = MixerMenuSelectActionGet;
        mUpdater.checkConnection();
        qDebug()<<"Check internet connection...";
        Warning::showWarning(tr("INFO"),tr("Check Conn"));
    }
    else if(index - 1 < mMixers.count())
    {
        QString str = mMixers[index - 1];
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
        if(mGeneralMenuAction == MixerMenuSelectActionGet)
        {
            Warning::showWarning(tr("INFO"),tr("Conn OK"));
            mUpdater.grabMixerUpdateFiles();
        }
    }
    else
    {
        Warning::showWarning(tr("ERROR"),tr("Not Connected"));
        mGeneralMenuAction = MixerMenuSelectActionNothing;
    }
}

void MixerSelectMenu::updateGrabResult(bool success)
{
    if(success)
    {
        if(mGeneralMenuAction == MixerMenuSelectActionGet)
        {
            mUpdater.deployMixer();
            Warning::showWarning(tr("INFO"),tr("Success!"));
            FileList mixerFileList("soundm");
            mMixers = mixerFileList.files(false);
            emit dataChanged(QModelIndex(), QModelIndex());
        }
    }
    else
    {
        Warning::showWarning(tr("ERROR"),tr("Not Updated"));
    }
    mGeneralMenuAction = MixerMenuSelectActionNothing;
}

void MixerSelectMenu::updateTimerEvent()
{
    if(mGeneralMenuAction == MixerMenuSelectActionGet)
    {
        mMarquee+=1;
        QString dots;
        if(mMarquee%3 == 0)dots=".";
        if(mMarquee%3 == 1)dots="..";
        if(mMarquee%3 == 2)dots="...";
        Warning::showWarning(tr("INFO"),tr("Downloading")+dots,2);
    }
}
