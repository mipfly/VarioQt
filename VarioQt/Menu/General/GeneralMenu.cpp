#include "GeneralMenu.h"

#include "ConnectivityMenu.h"
#include "UiMenu.h"
#include "BootloaderMenu.h"
#include "LocalizationMenu.h"
#include "Application/UpdateManager.h"
#include "Application/OsUpdateManager.h"
#include "Connectivity/NetStatsManager.h"
#include "FanetPlusMenu.h"
#include "MenuSizeMenu.h"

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
    return 9;
}

const QString GeneralMenu::captionForIndex(int index) const
{
    switch (index) {
    case Connectivity:
        return QString(tr("Connectivity"));
    case Localization:
        return QString(tr("Localization"));
    case UserInterface:
        return QString(tr("User Interface"));
    case MenuSize:
        return QString(tr("Menu Size"));
    case Bootloader:
        return QString(tr("Bootloader"));
    case Update:
        return QString(tr("Update"));
    case SystemUpdate:
        return QString(tr("System update"));
    case FanetPlus:
        return QString(tr("Traffic"));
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
    case UserInterface:
    case MenuSize:
    case Bootloader:
    case Localization:
    case FanetPlus:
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
    case Update:
    {
        if(NetStatsManager::instance().netStats.stats() != NetStats::InternetConnected)
        {
            Warning::showWarning(tr("Error"),tr("No internet"));
        }
        else
        {
            UpdateManager::instance().forceUpdate();
        }
        break;
    }
    case SystemUpdate:
        OsUpdateManager::instance().check(true);
        break;
    default:
        break;
    }
}

MenuListModel *GeneralMenu::modelForIndex(int index)
{
    switch (index) {
    case Connectivity:
        return new ConnectivityMenu(this);
    case Localization:
        return new LocalizationMenu(this);
    case UserInterface:
        return new UiMenu(this);
    case MenuSize:
        return new MenuSizeMenu(this);
    case Bootloader:
        return new BootloaderMenu(this);
    case FanetPlus:
        return new FanetPlusMenu(this);
    default:
        return nullptr;
    }
}

const QString GeneralMenu::descAtIndex(int index) const
{
    switch (index) {
    case Connectivity:
        return QString(tr("Setup bt or wifi connections, set remote buttons, connect account or change other connectivity and telemetry options. Send crash reports"));
    case Localization:
        return QString(tr("Set timezone, input units format and language"));
    case UserInterface:
        return QString(tr("Grab or set user interface file. New user interface files can be created in the MipFly account"));
    case MenuSize:
        return QString(tr("Set the text size used by the menus"));
    case Bootloader:
        return QString(tr("Bootload new or different firmware, calibrate the sensors"));
    case FanetPlus:
        return QString(tr("ADS-L and FANET traffic radio"));
    case Update:
        return QString(tr("Update to latest VarioQt version"));
    case SystemUpdate:
        return QString(tr("Update the system of the card (now %1). Online, or from a package copied to the osupdate folder")
                       .arg(OsUpdateManager::currentVersion()));
    default:
        return QString();
    }
}
