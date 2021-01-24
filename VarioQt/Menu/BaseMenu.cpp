#include "BaseMenu.h"

BaseMenu::BaseMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{

}

int BaseMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 2;
}

const QString BaseMenu::captionForIndex(int index) const
{
    Q_UNUSED ( index )
    return QString();
}

MenuListModel::MenuType BaseMenu::typeForIndex(int index) const
{
    Q_UNUSED ( index )
    return List;
}

void BaseMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void BaseMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( index )
    Q_UNUSED ( menuDialog )
}

MenuListModel *BaseMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString BaseMenu::descAtIndex(int index) const
{
    Q_UNUSED ( index )
    return QString();
}
