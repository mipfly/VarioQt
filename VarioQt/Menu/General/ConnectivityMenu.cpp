#include "ConnectivityMenu.h"
#include "BluetoothMenu.h"

#include "Ui/Warning.h"
#include "Ui/NumericInputDecimal.h"

ConnectivityMenu::ConnectivityMenu(MenuListModel *parentMenu,
                                   QObject *parent)
    : MenuListModel(parentMenu, parent)
{
    connect(&mUpdater,&Updater::connectionStatusResult,this,&ConnectivityMenu::internetAvailable,Qt::UniqueConnection);
    connect(&mAccountConnectionManager,&AccountConnectionManager::pairFinished,this,&ConnectivityMenu::accountConnectionFinished);
}

void ConnectivityMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

int ConnectivityMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 3;
}

const QString ConnectivityMenu::captionForIndex(int index) const
{
    switch (index) {
    case Bluetooth:
        return QString(tr("Bluetooth"));
    case Account:
        return QString(tr("Accout"));
    case MenuBack:
        return QString(tr("Back"));
    default:
        return QString();
    }
}

MenuListModel::MenuType ConnectivityMenu::typeForIndex(int index) const
{
    switch (index) {
    case MenuBack:
        return Back;
    case Bluetooth:
        return List;
    default:
        return Choice;
    }
}

void ConnectivityMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    switch (index) {
    case Account:
    {
        if(mConnectivityMenuAction == ConnectivityMenuActionNothing)
        {
            mConnectivityMenuAction = Account;
            mUpdater.checkConnection();
            qDebug()<<"Check internet connection...";
            Warning::showWarning(tr("INFO"),tr("Check Conn"));
        }
    }
    default:
        break;
    }
}

MenuListModel *ConnectivityMenu::modelForIndex(int index)
{
    switch (index) {
    case Bluetooth:
        return new BluetoothMenu(this);
    default:
        return nullptr;
    }
}

const QString ConnectivityMenu::descAtIndex(int index) const
{
    switch (index) {
    case Account:
        return QString(tr("Connect MipFly account to device to share flights, user interfaces, sound profiles, live tracking and other"));
    case Bluetooth:
        return QString(tr("Connect and manage Bluetooth capable devices"));
    default:
        return QString();
    }
}

void ConnectivityMenu::connectToAccount() {

    if(mConnectivityMenuAction == Account)
        {
            NumericInputDecimal *nid = new NumericInputDecimal;
            nid->setCaption("PIN");
            nid->setMax(9999);
            nid->move(240/2 - nid->width()/2,320/2 - nid->height()/2);
            nid->exec();

            int pin = nid->value();
            mAccountConnectionManager.connectAccount(pin);

            delete nid;
        }
}

void ConnectivityMenu::internetAvailable(bool connected)
{
    if (connected)
    {
        connectToAccount();
    }
}

void ConnectivityMenu::accountConnectionFinished(bool success)
{
    if(success)
    {
        Warning::showWarning(tr("INFO"),tr("Success!"));
    }
    else
    {
        Warning::showWarning(tr("INFO"),tr("Fail!"));
    }
    mConnectivityMenuAction = ConnectivityMenuActionNothing;
}
