#include "ConnectivityMenu.h"
#include "BluetoothMenu.h"
#include "TelemetryMenu.h"

#include "Ui/Warning.h"
#include "Ui/NumericInputDecimal.h"
#include "Application/ApplicationManager.h"
#include "Utils/PowerOffManager.h"
#include "WiFiMenu.h"
#include "RemoteSetupMenu.h"
#include "Connectivity/ConnectivityManager.h"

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
    return 9;
}

const QString ConnectivityMenu::captionForIndex(int index) const
{
    switch (index) {
    case Bluetooth:
        return QString(tr("Bluetooth"));
    case Remote:
        return QString(tr("Remote"));
    case Telemetry:
        return QString(tr("Telemetry"));
    case LiveTrack:
    {
        if(ConnectivityManager::instance().liveTracking.liveTrackingEnabled())
        {
            return QString(tr("LiveTrack - On"));
        }
        else
        {
            return QString(tr("LiveTrack - Off"));
        }
    }
    case WiFi:
        return QString(tr("WiFi"));
    case Account:
        return QString(tr("Account"));
    case MassStorage:
        return QString(tr("Mass Storage"));
    case Tty:
        return QString(tr("Activate tty"));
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
    case Telemetry:
    case WiFi:
    case Remote:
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
        break;
    }
    case LiveTrack:
    {
        if(ConnectivityManager::instance().liveTracking.liveTrackingEnabled())
        {
            ConnectivityManager::instance().liveTracking.setLiveTrackingEnabled(false);
        }
        else
        {
            ConnectivityManager::instance().liveTracking.setLiveTrackingEnabled(true);
        }
        break;
    }
    case Tty:
    {
        if(ApplicationManager::instance().getTtyMode())
        {
            Warning::showWarning(tr("TTY error"), tr("Active"), 1);
        }
        else
        {
            Warning::showWarning(tr("TTY mode"), tr("ACTIVATED"), 5);
            system("modprobe g_serial");
            ApplicationManager::instance().setTtyMode(true);
        }
        break;
    }
    case MassStorage:
    {
        if(ApplicationManager::instance().getTtyMode())
        {
            Warning::showWarning(tr("TTY mode active"), tr("Pls. Reboot!"), 5);
        }
        else
        {
            PowerOffManager *p = new PowerOffManager();
            p->massStorageActivate();
            Warning::showWarning(tr("MASS STORAGE MODE"), tr("HOLD F TO EXIT"), 5);
        }
        break;
    }
    default:
        break;
    }

    emit dataChanged(QModelIndex(),QModelIndex());
}

MenuListModel *ConnectivityMenu::modelForIndex(int index)
{
    switch (index) {
    case Bluetooth:
        return new BluetoothMenu(this);
    case Remote:
        return new RemoteSetupMenu(this);
    case Telemetry:
        return new TelemetryMenu(this);
    case WiFi:
        return new WiFiDeviceMenu(this);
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
    case LiveTrack:
        return QString(tr("Enable or disable LiveTracking. Depending on how your account is set up live data can also be forwarded to other trackers"));
    case Remote:
        return QString(tr("Setup remote button actions"));
    case WiFi:
        return QString(tr("Connect and manage WiFi networks. Compatible WiFi dongle required"));
    case MassStorage:
        return QString(tr("Switch to mass storage mode for USB OTG. Tty mode must not be activated in this session"));
    case Tty:
        return QString(tr("Enable tty mode. This will enable console debugging via USB OTG. It can lead to unstable system"));
    case Telemetry:
        return QString(tr("Set telemetry postscale to reduce message number and select messages to generate"));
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
