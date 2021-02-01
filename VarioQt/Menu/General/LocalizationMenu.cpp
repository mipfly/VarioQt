#include "LocalizationMenu.h"

#include "TimezoneMenu.h"
#include "LanguageMenu.h"
#include "UnitInputMenu.h"

LocalizationMenu::LocalizationMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{

}

int LocalizationMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 4;
}

const QString LocalizationMenu::captionForIndex(int index) const
{
    switch (index) {
    case Timezone:
        return QString(tr("Timezone"));
    case Language:
        return QString(tr("Language"));
    case Units:
        return QString(tr("Input Units"));
    case MenuBack:
        return QString(tr("Back"));
    default:
        return QString();
    }
}

MenuListModel::MenuType LocalizationMenu::typeForIndex(int index) const
{
    switch (index) {
    case Timezone:
    case Language:
    case Units:
        return List;
    case MenuBack:
        return Back;
    default:
        return Choice;
    }
}

void LocalizationMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void LocalizationMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( index )
    Q_UNUSED ( menuDialog )
}

MenuListModel *LocalizationMenu::modelForIndex(int index)
{
    switch (index) {
    case Timezone:
        return new TimezoneMenu(this);
    case Language:
        return new LanguageMenu(this);
    case Units:
        return new UnitInputMenu(this);
    default:
        return nullptr;
        break;
    }
}

const QString LocalizationMenu::descAtIndex(int index) const
{
    switch (index) {
    case Timezone:
        return QString(tr("Select timezone from a list of named timezones"));
    case Language:
        return QString(tr("Select menu language"));
    case Units:
        return QString(tr("Select the units used for input in the menu. The choices doesn't affect user interface elements. For the UI the units are selected from the builder"));
    default:
        return QString();
    }
}
