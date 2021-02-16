#include "MapNavigationMenu.h"

#include "AirspaceMenu.h"
#include "AirspaceOptionsMenu.h"
#include "MapMenu.h"
#include "MapOptionsMenu.h"

MapNavigationMenu::MapNavigationMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{

}

int MapNavigationMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 5;
}

const QString MapNavigationMenu::captionForIndex(int index) const
{
    switch (index) {
    case Airspace:
        return QString(tr("Airspace"));
    case AirspaceOptions:
        return QString(tr("Airspace Opt."));
    case Map:
        return QString(tr("Map"));
    case MapOptions:
        return QString(tr("Map Opt."));
    case MenuBack:
        return QString(tr("Back"));
    default:
        return QString();
        break;
    }
}

MenuListModel::MenuType MapNavigationMenu::typeForIndex(int index) const
{
    Q_UNUSED ( index )
    if(index == MenuBack)return Back;
    return List;
}

void MapNavigationMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void MapNavigationMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( index )
    Q_UNUSED ( menuDialog )
}

MenuListModel *MapNavigationMenu::modelForIndex(int index)
{
    switch (index) {
    case Airspace:
        return new AirspaceMenu(this);
    case AirspaceOptions:
        return new AirspaceOptionsMenu(this);
    case Map:
        return new MapMenu(this);
    case MapOptions:
        return new MapOptionsMenu(this);
    default:
        return nullptr;
        break;
    }
}

const QString MapNavigationMenu::descAtIndex(int index) const
{
    switch (index) {
    case Airspace:
        return QString(tr("Select active airspaces"));
    case AirspaceOptions:
        return QString(tr("Set airspace options"));
    case Map:
        return QString(tr("Select active topo map"));
    case MapOptions:
        return QString(tr("Set topo map options"));
    default:
        return QString();
        break;
    }
}
