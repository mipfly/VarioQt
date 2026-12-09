#include "MainMenu.h"
#include "MenuDialog.h"
#include "Utils/PowerOffManager.h"
#include "Ui/ChooseInput.h"
#include "Ui/Warning.h"
#include "Ui/AboutDialog.h"
#include "Application/BuildInfo.h"
#include "Menu/Sound/SoundMenu.h"
#include "Menu/General/GeneralMenu.h"
#include "Menu/FlightsMenu.h"
#include "Application/Version.h"
#include "Nmea/NmeaParserManager.h"
#include "Connectivity/AccountConnectionManager.h"
#include "Avionics/AvionicsMenu.h"
#include "Map/MapNavigationMenu.h"
#include "Task/TaskMenu.h"
#include "Application/SimulationPolicy.h"

MainMenu::MainMenu(const MenuDialog &menuDialog,
                   MenuListModel *parentMenu,
                   QObject *parent)
    : MenuListModel(parentMenu, parent),
      menuDialog(menuDialog)
{}

int MainMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    // DEMO is the last entry: absent on targets whose policy has no DEMO.
    return SimulationPolicy::demoAvailable() ? 9 : 8;
}

const QString MainMenu::captionForIndex(int index) const
{
    switch(index)
    {
    case Demo:
        return SimulationPolicy::demoMenuCaption();
    case Sound:
        return QString(tr("Sound"));
    case General:
        return QString(tr("General"));
    case Navigation:
        return QString(tr("Navigation Maps"));
    case Task:
        return QString(tr("Navigation Task"));
    case Flights:
        return QString(tr("Flights"));
    case Avionics:
        return QString(tr("Avionics"));
    case About:
        return QString(tr("About"));
    case TurnOff:
        return QString(tr("Turn Off"));
    default:
        return QString();
    }
}

MenuListModel::MenuType MainMenu::typeForIndex(int index) const
{
    switch (index)
    {
    case About:
    case TurnOff:
    case Demo:
        return Choice;
    default:
        return List;
    }
}

void MainMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

MenuListModel* MainMenu::modelForIndex(int index)
{
    switch (index) {
    case Sound:
        return new SoundMenu(this);
    case General:
        return new GeneralMenu(this);
    case Navigation:
        return new MapNavigationMenu(this);
    case Task:
        return new TaskMenu(this);
    case Flights:
        return new FlightsMenu(this);
    case Avionics:
        return new AvionicsMenu(this);
    default:
        return nullptr;
    }
}

const QString MainMenu::descAtIndex(int index) const
{
    switch(index) {
    case Demo:
        return SimulationPolicy::demoMenuDescription();
    case Sound:
        return QString(tr("Sound options"));
    case General:
        return QString(tr("General, connectivity and reports options"));
    case Navigation:
        return QString(tr("Maps and navigation options"));
    case Task:
        return QString(tr("Task navigation options"));
    case Flights:
        return QString(tr("Manage recorded flights"));
    case Avionics:
        return QString(tr("Flight algorithms related settings"));
    case About:
    {
        QString ret = Version::VarioQTVersion()+" ("+BuildInfo::commitShort()+(BuildInfo::modified() ? "*" : "")+")\n";
        ret += Version::OSVersion()+"\n";
        ret += Version::getFirmwareVersion()+"\n";


        ret+= "id = " + AccountConnectionManager().accountId();

        ret += "\n\n"+BuildInfo::dateTimeUtc()+"\n";
        ret += NmeaParserManager::instance().varioSerialNumber();

        return ret;
    }
    case TurnOff:
        return QString(tr("Turn off or restart the device"));
    default:
        return QString();
    }
}

void MainMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    switch (index) {
    case Demo:
        if (SimulationPolicy::demoAvailable()) menuDialog.requestDemo();
        break;
    case About:
        AboutDialog::showAbout();
        break;
    case TurnOff:
    {
        ChooseInput *ci = new ChooseInput;
        ci->setCaption(tr("Power off"));
        ci->setValue(tr("Power Off"));
        ci->setChouse1(tr("Pwr. Off"));
        ci->setChouse2(tr("Restart"));
        ci->setChouse3(tr("Cancel"));

        ci->exec();

        if(ci->choice()==1)
        {
#ifndef __ARMEL__
            if (PowerOffManager::instance().exitProgram())
                Warning::showWarning(tr("INFO"), tr("Exiting"), 5);
            else
                Warning::showWarning(tr("Unavailable"), tr("Flying or exiting"), 5);
#else
            if (PowerOffManager::instance().powerOff())
                Warning::showWarning(tr("INFO"), tr("Powering Off!"), 5);
            else
                Warning::showWarning(tr("Unavailable"), tr("Flying or exiting"), 5);
#endif
        }
        if(ci->choice()==2)
        {
#ifndef __ARMEL__

#else
            if (PowerOffManager::instance().reboot())
                Warning::showWarning(tr("INFO"), tr("Restarting!"), 5);
            else
                Warning::showWarning(tr("Unavailable"), tr("Flying or exiting"), 5);
#endif
        }
        break;
    }
    default:
        break;
    }
}
