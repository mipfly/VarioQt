#include "FanetPlusMenu.h"
#include "Hardware/HardwareManager.h"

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
    return 5;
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
            return QString(tr("Receive Enabled - On"));
        else
            return QString(tr("Receive Enabled - Off"));
    }
    case FlarmEnabled:
    {
        if(HardwareManager::instance().fanetPlusInterface().flarmEnabled())
            return QString(tr("FLARM Enabled - On"));
        else
            return QString(tr("FLARM Enabled - Off"));
    }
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
        return QString(tr("Enable or disable module power"));
    case ReceiveEnabled:
        return QString(tr("Enable or disable module reception. If power is enabled the module will still work as a beacon. "));
    case FlarmEnabled:
        return QString(tr("Enable or disable Flarm beacon messages. "));
    case About:
    {
        QString ret;
        if(HardwareManager::instance().fanetPlusInterface().flarmDetected())
        {
            ret+=tr("Fanet+ module detected \n");
            ret+=tr("ID=")+HardwareManager::instance().fanetPlusInterface().id() + "\n";
            ret+=tr("Flarm expiration:\n")+HardwareManager::instance().fanetPlusInterface().flarmExpiration().toString("yyyy.MM.dd") + "\n";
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
