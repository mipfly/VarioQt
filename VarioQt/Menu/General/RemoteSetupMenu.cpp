#include "RemoteSetupMenu.h"

#include "Hardware/HardwareManager.h"
#include "Ui/Warning.h"

RemoteSetupMenu::RemoteSetupMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{

}

int RemoteSetupMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 7;
}

const QString RemoteSetupMenu::captionForIndex(int index) const
{
    switch(index) {
    case RemoteMenuKey1:
        return QString(tr("KEY:Left/Up"));
    case RemoteMenuKey2:
        return QString(tr("KEY:Right/Down"));
    case RemoteMenuKey3:
        return QString(tr("KEY:Enter"));
    case RemoteMenuLongKey1:
        return QString(tr("KEY:Esc"));
    case RemoteMenuLongKey2:
        return QString(tr("KEY:Function"));
    case RemoteMenuLongKey3:
        return QString(tr("KEY:Menu"));
    case RemoteMenuBack:
        return QString(tr("Back"));
    default:
        return QString();
    }
}

MenuListModel::MenuType RemoteSetupMenu::typeForIndex(int index) const
{
    if (index == RemoteMenuBack) {
        return Back;
    }
    return Choice;
}

void RemoteSetupMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void RemoteSetupMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    if(index >= RemoteMenuKey1 && index <= RemoteMenuLongKey3)
    {
        if(keyMapIndex < 0)
        {
            Warning::showWarning(tr("ACTION"),tr("Press remote button"),1);
            HardwareManager::instance().inputThread.setEmitKeypress(false);
            keyMapIndex = index;
            connect(&HardwareManager::instance().inputThread,&InputThread::keyCode,this,&RemoteSetupMenu::remoteKeyCode);
        }
        else
        {
            Warning::showWarning(tr("WARNING"),tr("Button not set"),2);
        }
    }
}

void RemoteSetupMenu::remoteKeyCode(int key)
{
    if(keyMapIndex < 0)return;

    if(keyMapIndex == RemoteMenuKey1)
        HardwareManager::instance().inputThread.setKeyShortPress1(key);
    if(keyMapIndex == RemoteMenuKey2)
        HardwareManager::instance().inputThread.setKeyShortPress2(key);
    if(keyMapIndex == RemoteMenuKey3)
        HardwareManager::instance().inputThread.setKeyShortPress3(key);

    if(keyMapIndex == RemoteMenuLongKey1)
        HardwareManager::instance().inputThread.setKeyLongPress1(key);
    if(keyMapIndex == RemoteMenuLongKey2)
        HardwareManager::instance().inputThread.setKeyLongPress2(key);
    if(keyMapIndex == RemoteMenuLongKey3)
        HardwareManager::instance().inputThread.setKeyLongPress3(key);

    Warning::showWarning(tr("INFO"),tr("Key Mapped"),2);

    keyMapIndex = -1;
    HardwareManager::instance().inputThread.setEmitKeypress(true);
}

MenuListModel *RemoteSetupMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString RemoteSetupMenu::descAtIndex(int index) const
{
    Q_UNUSED ( index )
    return QString();
}
