#include "UiMenu.h"
#include "Ui/DynamicUi.h"
#include "Ui/Warning.h"
#include "Application/ApplicationManager.h"

UiMenu::UiMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent),
    mUiFileList("ui/")
{
    connect(&mUpdater,SIGNAL(grabUpdateResult(bool)),this,SLOT(updateGrabResult(bool)),Qt::UniqueConnection);
    connect(&mUpdater,SIGNAL(connectionStatusResult(bool)),this,SLOT(internetAvailable(bool)),Qt::UniqueConnection);

    mUpdater.setUserId(mAccountConnectionManager.accountId());
    mUpdater.setUserKey(mAccountConnectionManager.accountKey());

    mTimer.setInterval(1000);
    connect(&mTimer,SIGNAL(timeout()),this,SLOT(updateTimerEvent()));
    mTimer.start();

    mUiFileNames = mUiFileList.files(false);
}

int UiMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return mUiFileNames.count()+3;
}

const QString UiMenu::captionForIndex(int index) const
{
    if(index==GetItem)return QString(tr("Get UI"));
    if(index==Rotate)return QString(tr("Rotate UI"));
    if(index-2 < mUiFileNames.count())
    {
        QString str = mUiFileNames[index-2];
        DynamicUi du(nullptr);
        if(str+".xml" == du.uiFile())
        {
            str = ">" + str;
        }
        return str;
    }
    else
        return QString(tr("Back"));
}

void UiMenu::internetAvailable(bool connected)
{
    if(connected)
    {
        if(mMenuAction == MenuSelectActionGet)
        {
            Warning::showWarning(tr("INFO"),tr("Conn OK"));
            mUpdater.grabUiUpdateFiles();
        }
    }
    else
    {
        Warning::showWarning(tr("ERROR"),tr("Not Connected"));
        mMenuAction = MenuSelectActionNothing;
    }
}

void UiMenu::updateGrabResult(bool success)
{
    if(success)
    {
        if(mMenuAction == MenuSelectActionGet)
        {
            mUpdater.deployUi();
            Warning::showWarning(tr("INFO"),tr("Success!"));
            FileList mixerFileList("soundm");
            mUiFileNames = mUiFileList.files(false);
            emit dataChanged(QModelIndex(), QModelIndex());
        }
    }
    else
    {
        Warning::showWarning(tr("ERROR"),tr("Not Updated"));
    }
    mMenuAction = MenuSelectActionNothing;
}

void UiMenu::updateTimerEvent()
{
    if(mMenuAction == MenuSelectActionGet)
    {
        mMarquee+=1;
        QString dots;
        if(mMarquee%3 == 0)dots=".";
        if(mMarquee%3 == 1)dots="..";
        if(mMarquee%3 == 2)dots="...";
        Warning::showWarning(tr("INFO"),tr("Downloading")+dots,2);
    }
}

MenuListModel::MenuType UiMenu::typeForIndex(int index) const
{
    if (index == mUiFileNames.count()+2) {
        return Back;
    }
    return Choice;
}

void UiMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void UiMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    if(index == Rotate)
    {
        ApplicationManager::instance().setLandscapeMode(!ApplicationManager::instance().landscapeMode());
    }
    else if(index == GetItem)
    {
        mMenuAction = MenuSelectActionGet;
        mUpdater.checkConnection();
        qDebug()<<"Check internet connection...";
        Warning::showWarning(tr("INFO"),tr("Check Conn"));
    }
    else if(index - 2 < mUiFileNames.count())
    {
        QString str = mUiFileNames[index - 2];
        DynamicUi(nullptr).setUiFile(str+".xml");
        Warning::showWarning(tr("INFO"),tr("Config saved"), 1);
    }
}

MenuListModel *UiMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString UiMenu::descAtIndex(int index) const
{
    Q_UNUSED ( index )
    return QString();
}
