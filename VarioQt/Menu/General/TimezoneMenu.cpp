#include "TimezoneMenu.h"
#include "Ui/Warning.h"
#include "MenuDialog.h"

TimezoneMenu::TimezoneMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{
    mgr = new TimezoneManager();
}

int TimezoneMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    int items;
    if(region == "")
        items = mgr->getRegionCount();
    else
        items = mgr->getSubRegionCount(region);
    return items+1;
}

const QString TimezoneMenu::captionForIndex(int index) const
{
    Q_UNUSED ( index )
    switch(index) {
    case MenuBack:
        return QString(tr("Back"));
    }
    QString item;
    if(region == "")
        item = mgr->getRegion(index-1);
    else
        item = mgr->getSubRegion(region,index-1);
    if(region == "UTC")return "UTC";
    else
        return item.replace(region+"/","");
}

MenuListModel::MenuType TimezoneMenu::typeForIndex(int index) const
{
    if (index == MenuBack) {
        return Back;
    }
    return Choice;
}

void TimezoneMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void TimezoneMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    QString item;
    if(region == "")
        item = mgr->getRegion(index-1);
    else
        item = mgr->getSubRegion(region,index-1);

    if(region == "")
    {
        region = item;
        menuDialog.selectIndex(0);
    }
    else
    {
        mgr->setTimezone(item);
        Warning::showWarning(tr("INFO"),tr("Timezone saved"), 1);
    }
    emit dataChanged(QModelIndex(), QModelIndex());
}

MenuListModel *TimezoneMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString TimezoneMenu::descAtIndex(int index) const
{
    Q_UNUSED ( index )
    return QString(tr("Timezone modifications requires reboot to take effect!"));
}
