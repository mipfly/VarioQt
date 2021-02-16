#include "MapMenu.h"

#include <QDir>

#include "Ui/Warning.h"
#include "Application/MapPlotUiSettings.h"

MapMenu::MapMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{
    QDir dir("maps");
    dir.setFilter(QDir::Files);
    dir.setSorting(QDir::Name);
    mMaps = dir.entryList();
}

int MapMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return mMaps.count()+2;
}

const QString MapMenu::captionForIndex(int index) const
{
    if(index==0)return QString(tr("Auto"));
    if(index-1 < mMaps.count())
    {
        QString str = mMaps[index-1];
        str.replace(QString(".mbtiles"), QString(""));
        return str;
    }
    else
        return QString(tr("Back"));
}

MenuListModel::MenuType MapMenu::typeForIndex(int index) const
{
    if (index == mMaps.count()+1) {
        return Back;
    }
    return Choice;
}

void MapMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void MapMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )

    MapPlotUiSettings mapSettings;
    if(index == 0)
    {
        mapSettings.setMapName("AUTO");
        Warning::showWarning(tr("INFO"),tr("Map set to auto"), 1);
    }
    else if(index - 1 < mMaps.count())
    {
        QString str = mMaps[index - 1];
        str.replace(QString(".mbtiles"), QString(""));
        mapSettings.setMapName(str);
        Warning::showWarning(tr("INFO"),tr("Map was saved"), 1);
    }
}

MenuListModel *MapMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString MapMenu::descAtIndex(int index) const
{
    if(index == 0)
        return QString(tr("Automatically set the map based on your possition. This option is the preffered one unless you want to explicitly use another predetermined map in case of data overlap"));
    return QString();
}
