#include "TelemetryMenu.h"

#include "Connectivity/BtServerManager.h"
#include "Ui/NumericInput.h"

TelemetryMenu::TelemetryMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{

}

int TelemetryMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 3;
}

const QString TelemetryMenu::captionForIndex(int index) const
{
    switch (index) {
    case GpsPostscale:
    {
        if(BtServerManager::instance().btServer == nullptr)
            return QString(tr("GPSPostscale - NAN"));
        else
        {
            return QString(tr("GPSPostscale - ")) + QString::number(BtServerManager::instance().btServer->getGpsPostscale());
        }
    }
    case VarioPostscale:
    {
        if(BtServerManager::instance().btServer == nullptr)
            return QString(tr("VarioPostscale - NAN"));
        else
        {
            return QString(tr("VarioPostscale - ")) + QString::number(BtServerManager::instance().btServer->getVarioPostscale());
        }
    }
    case MenuBack:
        return QString(tr("Back"));
    default:
        return QString();
        break;
    }
}

MenuListModel::MenuType TelemetryMenu::typeForIndex(int index) const
{
    switch (index) {
    case MenuBack:
        return Back;
        break;
    default:
        return Choice;
        break;
    }
}

void TelemetryMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void TelemetryMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    if(index == GpsPostscale)
    {
        if(BtServerManager::instance().btServer != nullptr)
        {
            NumericInput *ni = new NumericInput();
            ni->setMax(10);
            ni->setMin(0);
            ni->setValue(BtServerManager::instance().btServer->getGpsPostscale());
            ni->setCaption(tr("GPS Postscale"));
            ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
            ni->exec();

            BtServerManager::instance().btServer->setGpsPostscale(ni->value());
            delete ni;
        }
    }
    if(index == VarioPostscale)
    {
        if(BtServerManager::instance().btServer != nullptr)
        {
            NumericInput *ni = new NumericInput();
            ni->setMax(10);
            ni->setMin(0);
            ni->setValue(BtServerManager::instance().btServer->getVarioPostscale());
            ni->setCaption(tr("Vario Postscale"));
            ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
            ni->exec();

            BtServerManager::instance().btServer->setVarioPostscale(ni->value());
            delete ni;
        }
    }
}

MenuListModel *TelemetryMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString TelemetryMenu::descAtIndex(int index) const
{
    switch (index) {
    case GpsPostscale:
        return QString(tr("Set GPS postscale. If set to 1 every message will be sent. Otherwhise only every Xth message will be sent. Default rate is 5 Hz. Set to 0 to disable"));
        break;
    case VarioPostscale:
        return QString(tr("Set Vario postscale. If set to 1 every message will be sent. Otherwhise only every Xth message will be sent. Default rate is 10 Hz. Set to 0 to disable"));
        break;
    default:
        break;
    }
    return QString();
}
