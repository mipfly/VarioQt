#include "MainMenu.h"

MainMenu::MainMenu(const MenuDialog &menuDialog,
                   MenuListModel *parentMenu,
                   QObject *parent)
    : MenuListModel(parentMenu, parent),
      menuDialog(menuDialog)
{}

int MainMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 3;
}

const QString MainMenu::captionForIndex(int index) const
{
    switch(index)
    {
    case Sound:
        return QString(tr("SOUND"));
    case Navigation:
        return QString(tr("NAVIGATION/MAPS"));
    case Task:
        return QString(tr("NAVIGATION/TASK"));
    default:
        return QString();
    }
}

MenuListModel::MenuType MainMenu::typeForIndex(int index) const
{
    Q_UNUSED (index)
    return List;
}

void MainMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

MenuListModel* MainMenu::modelForIndex(int index)
{
    Q_UNUSED (index)
    return nullptr;
}

const QString MainMenu::descAtIndex(int index) const
{
    switch(index) {
    case Sound:
        return QString(tr("Sound options"));
    case Navigation:
        return QString(tr("Maps and navigation options"));
    case Task:
        return QString(tr("Task navigation options"));
    default:
        return QString();
    }
}

void MainMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED (index)
    Q_UNUSED ( menuDialog )
}
