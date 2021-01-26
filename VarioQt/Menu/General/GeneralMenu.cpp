#include "GeneralMenu.h"

#include "ConnectivityMenu.h"
#include "BootloaderMenu.h"

GeneralMenu::GeneralMenu(MenuListModel *parentMenu,
                   QObject *parent)
    : MenuListModel(parentMenu, parent)
{}

void GeneralMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

int GeneralMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 3;
}

const QString GeneralMenu::captionForIndex(int index) const
{
    switch (index) {
    case Connectivity:
        return QString(tr("Connectivity"));
    case Bootloader:
        return QString(tr("Bootloader"));
    case MenuBack:
        return QString(tr("Back"));
    default:
        return QString();
    }
}

MenuListModel::MenuType GeneralMenu::typeForIndex(int index) const
{
    switch (index) {
    case Connectivity:
    case Bootloader:
        return List;
    case MenuBack:
        return Back;
    default:
        return Choice;
    }
}

void GeneralMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    switch (index) {

    default:
        break;
    }
}

MenuListModel *GeneralMenu::modelForIndex(int index)
{
    switch (index) {
    case Connectivity:
        return new ConnectivityMenu(this);
    case Bootloader:
        return new BootloaderMenu(this);
    default:
        return nullptr;
    }
}

const QString GeneralMenu::descAtIndex(int index) const
{
    switch (index) {
    case Connectivity:
        return QString(tr("Setup bt or wifi connections, set remote buttons, connect account or change other connectivity and telemetry options. Send crash reports"));
    case Bootloader:
        return QString(tr("Bootload new or different firmware"));
    default:
        return QString();
    }
}
