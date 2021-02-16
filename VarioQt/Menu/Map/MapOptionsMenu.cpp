#include "MapOptionsMenu.h"

#include <Application/MapPlotUiSettings.h>

MapOptionsMenu::MapOptionsMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{

}

int MapOptionsMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 3;
}

const QString MapOptionsMenu::captionForIndex(int index) const
{
    switch (index) {
    case Woods:
    {

        bool showWoods = MapPlotUiSettings().showWoods();
        if(showWoods == true)
            return QString(tr("Show Woods - On"));
        else
            return QString(tr("Show Woods - Off"));
    }
    case HighContrast:
    {
        if(MapPlotUiSettings().highContrastMap())
            return QString(tr("High contrast - On"));
        else
            return QString(tr("High contrast - Off"));
    }
    case MenuBack:
        return QString(tr("Back"));
    default:
        return QString();
        break;
    }
}

MenuListModel::MenuType MapOptionsMenu::typeForIndex(int index) const
{
    if(index == MenuBack)return Back;
    return Choice;
}

void MapOptionsMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void MapOptionsMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    switch (index) {
    case Woods:
    {
        bool showWoods = MapPlotUiSettings().showWoods();
        if(showWoods == true)MapPlotUiSettings().setShowWoods(false);
        else MapPlotUiSettings().setShowWoods(true);
        emit dataChanged(QModelIndex(), QModelIndex());
        break;
    }
    case HighContrast:
    {
        bool actualContrast = MapPlotUiSettings().highContrastMap();
        MapPlotUiSettings().setHighContrastMap(!actualContrast);
        emit dataChanged(QModelIndex(), QModelIndex());
        break;
    }
    default:
        break;
    }
}

MenuListModel *MapOptionsMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString MapOptionsMenu::descAtIndex(int index) const
{
    switch (index) {
    case Woods:
        return QString(tr("Hide or show woods on the topo map"));
    case HighContrast:
        return QString(tr("Increase the contrast for how the fonst are displayed on the map"));
    default:
        return QString();
        break;
    }
}
