#include "TelemetryMenu.h"

#include "Connectivity/BtServerManager.h"
#include "Ui/NumericInput.h"

TelemetryMenu::TelemetryMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{

}

int TelemetryMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 8;
}

const QString TelemetryMenu::captionForIndex(int index) const
{
    switch (index) {
    case FanetPlusEnabled:
        return (BtServerManager::instance().btServer->getGpsEnabled()) ?
                    QString(tr("FANET+ Enabled - On")) : QString(tr("FANET+ Enabled - Off"));
    case GpsEnabled:
        return (BtServerManager::instance().btServer->getGpsEnabled()) ?
                    QString(tr("GPS Enabled - On")) : QString(tr("GPS Enabled - Off"));
    case PovEnabled:
        return (BtServerManager::instance().btServer->getPovEnabled()) ?
                    QString(tr("POV Enabled - On")) : QString(tr("POV Enabled - Off"));
    case Lxwp0Enabled:
        return (BtServerManager::instance().btServer->getLxwp0Enabled()) ?
                    QString(tr("Lxwp0 Enabled - On")) : QString(tr("Lxwp0 Enabled - Off"));
    case Lk8exEnabled:
        return (BtServerManager::instance().btServer->getLk8ex1Enabled()) ?
                    QString(tr("Lk8ex Enabled - On")) : QString(tr("Lk8ex Enabled - Off"));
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
    if(index == FanetPlusEnabled)
    {
        BtServerManager::instance().btServer->setFanetPlusEnabled(
                    !BtServerManager::instance().btServer->getFanetPlusEnabled());
    }
    if(index == GpsEnabled)
    {
        BtServerManager::instance().btServer->setGpsEnabled(
                    !BtServerManager::instance().btServer->getGpsEnabled());
    }
    if(index == PovEnabled)
    {
        BtServerManager::instance().btServer->setPovEnabled(
                    !BtServerManager::instance().btServer->getPovEnabled());
    }
    if(index == Lxwp0Enabled)
    {
        BtServerManager::instance().btServer->setLxwp0Enabled(
                    !BtServerManager::instance().btServer->getLxwp0Enabled());
    }
    if(index == Lk8exEnabled)
    {
        BtServerManager::instance().btServer->setLk8ex1Enabled(
                    !BtServerManager::instance().btServer->getLk8ex1Enabled());
    }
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
    emit dataChanged(QModelIndex(),QModelIndex());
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
