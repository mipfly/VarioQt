#include "AvionicsMenu.h"
#include "AlgorithmsMenu.h"
#include "AirSpeedMenu.h"
#include "PpgMenu.h"

AvionicsMenu::AvionicsMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{

}

int AvionicsMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 4;
}

const QString AvionicsMenu::captionForIndex(int index) const
{
    switch (index) {
    case AirSpeed:
        return QString(tr("Air speed"));
    case Algorithms:
        return QString(tr("Algorithms"));
    case Ppg:
        return QString(tr("Ppg"));
    case MenuBack:
        return QString(tr("Back"));
        break;
    default:
        return QString();
        break;
    }
}

MenuListModel::MenuType AvionicsMenu::typeForIndex(int index) const
{
    if(index == MenuBack)return Back;
    return List;
}

void AvionicsMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void AvionicsMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( index )
    Q_UNUSED ( menuDialog )
}

MenuListModel *AvionicsMenu::modelForIndex(int index)
{
    switch (index) {
    case AirSpeed:
        return new AirSpeedMenu(this);
    case Algorithms:
        return new AlgorithmsMenu(this);
    case Ppg:
        return new PpgMenu(this);
        break;
    default:
        return nullptr;
        break;
    }
    return nullptr;
}

const QString AvionicsMenu::descAtIndex(int index) const
{
    Q_UNUSED ( index )
    switch (index) {
    case Algorithms:
        return QString();
        break;
    default:
        return QString();
        break;
    }
}
