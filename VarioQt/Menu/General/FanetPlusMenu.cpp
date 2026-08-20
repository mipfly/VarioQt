#include "FanetPlusMenu.h"
#include "Hardware/HardwareManager.h"
#include "DataSources/FanetPlusManager.h"
#include <QtConcurrent/QtConcurrent>
#include "Ui/Warning.h"

FanetPlusMenu::FanetPlusMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{
    connect(&HardwareManager::instance().fanetPlusInterface(),
            &FanetPlusInterface::statusUpdated,
            this,
            &FanetPlusMenu::updateData);
}

int FanetPlusMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 6;
}

const QString FanetPlusMenu::captionForIndex(int index) const
{
    switch (index) {
    case PowerEnabled:
    {
        if(HardwareManager::instance().fanetPlusInterface().enabled())
            return QString(tr("Power Enabled - On"));
        else
            return QString(tr("Power Enabled - Off"));
    }
    case ReceiveEnabled:
    {
        if(HardwareManager::instance().fanetPlusInterface().receiveEnabled())
            return QString(tr("FANET Rx - On"));
        else
            return QString(tr("FANET Rx - Off"));
    }
    case FlarmEnabled:
    {
        if(HardwareManager::instance().fanetPlusInterface().flarmEnabled())
            return QString(tr("FLARM - On"));
        else
            return QString(tr("FLARM - Off"));
    }
    case FlashFirmware:
        return QString(tr("Flash Fw."));
    case About:
        return QString(tr("About"));
    case MenuBack:
        return QString(tr("Back"));
    default:
        break;
    }
    return QString();
}

void FanetPlusMenu::updateData()
{
    emit dataChanged(QModelIndex(),QModelIndex());
}

void FanetPlusMenu::firmwareUpdateFinished()
{
    Warning::showWarning(tr("Info!"),tr("Upd. Success!"));
}

void FanetPlusMenu::firmwareUpdateProgress(int prc)
{
    Warning::showWarning(tr("Info!"),QString::number(prc)+"%");
}

MenuListModel::MenuType FanetPlusMenu::typeForIndex(int index) const
{
    if(index == MenuBack)return Back;
    return Choice;
}

void FanetPlusMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void FanetPlusMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    switch (index) {
    case PowerEnabled:
        HardwareManager::instance().fanetPlusInterface().setEnabled(
                    !HardwareManager::instance().fanetPlusInterface().enabled());
        break;
    case ReceiveEnabled:
        HardwareManager::instance().fanetPlusInterface().setReceiveEnabled(
                    !HardwareManager::instance().fanetPlusInterface().receiveEnabled());
        break;
    case FlarmEnabled:
        HardwareManager::instance().fanetPlusInterface().setFlarmEnabled(
                    !HardwareManager::instance().fanetPlusInterface().flarmEnabled());
        break;
    case FlashFirmware:
        if(future.isRunning())
        {
            Warning::showWarning(tr("Error!"),tr("In Progress"));
        }
        else
        {
            if(true)//HardwareManager::instance().fanetPlusInterface().flarmDetected())
            {
                future=QtConcurrent::run(&HardwareManager::instance().fanetPlusInterface(),&FanetPlusInterface::flash);
                Warning::showWarning(tr("Info!"),tr("Upd. Start!"));
                connect(&HardwareManager::instance().fanetPlusInterface(),&FanetPlusInterface::updateFinished,this,&FanetPlusMenu::firmwareUpdateFinished);
                connect(&HardwareManager::instance().fanetPlusInterface(),&FanetPlusInterface::updateProgress,this,&FanetPlusMenu::firmwareUpdateProgress);
            }
            else
            {
                Warning::showWarning(tr("Error!"),tr("No Module"));
            }
        }
        break;
    default:
        break;
    }
    emit dataChanged(QModelIndex(),QModelIndex());
    Q_UNUSED ( menuDialog )
}

MenuListModel *FanetPlusMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString FanetPlusMenu::descAtIndex(int index) const
{
    switch (index) {
    case PowerEnabled:
        return QString(tr("Enable or disable module power."));
    case ReceiveEnabled:
        return QString(tr("FANET reception. Off still lets the module beacon."));
    case FlarmEnabled:
        return QString(tr("FLARM traffic. Off stops reception and transmission."));
    case FlashFirmware:
        return QString(tr("Flash firmware. FLARM stops at the expiry date."));
    case About:
    {
        QString ret;
        if(HardwareManager::instance().fanetPlusInterface().flarmDetected())
        {
            const QDate expiry = HardwareManager::instance().fanetPlusInterface().flarmExpiration();

            ret+=tr("Module detected \n");
            ret+=tr("ID=")+HardwareManager::instance().fanetPlusInterface().id() + "\n";
            ret+=tr("Targets: ")+QString::number(FanetPlusManager::instance().trackedCrafts().count()) + "\n";
            ret+=tr("Flarm expiration:\n")+expiry.toString("yyyy.MM.dd") + "\n";

            // Past the expiry date the module answers commands but will not
            // work FLARM at all, which is worth saying before a pilot flies.
            if(expiry.isValid() && expiry < QDate::currentDate())
                ret+=tr("EXPIRED - flash fw.\n");

            return ret;
        }
        else
        {
            return QString(tr("Module not installed!"));
        }
    }
    default:
        break;
    }
    return QString();
}
