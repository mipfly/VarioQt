#include "ConnectivityMenu.h"
#include "BluetoothMenu.h"
#include "TelemetryMenu.h"

#include <QElapsedTimer>
#include <QFile>
#include <QProcess>
#include <QThread>

#include "Ui/Warning.h"
#include "Ui/NumericInputDecimal.h"
#include "Application/ApplicationManager.h"
#include "MenuDialog.h"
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
    return 10;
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
    case GpsStatus:
        return QString(tr("GPS status"));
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
        activateTty();
        break;
    }
    case GpsStatus:
    {
        /* The satellite view is not one of the layout pages, so it is opened
           here and closed again with button 4. */
        ApplicationManager::instance().showGpsStatusPage();
        menuDialog.hide();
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
            if (PowerOffManager::instance().massStorageActivate())
                Warning::showWarning(tr("MASS STORAGE MODE"), tr("HOLD F TO EXIT"), 5);
            else
                Warning::showWarning(tr("Unavailable"), tr("Flying or exiting"), 5);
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
    case GpsStatus:
        return QString(tr("Show satellites in view and fix quality. Press button 4 to return"));
    default:
        return QString();
    }
}

/* Bring up the USB serial console.

   Loading g_serial only creates /dev/ttyGS0 and makes the PC enumerate a serial
   interface — on its own it leaves that interface silent, because nothing is
   attached to the port. The device has no getty for ttyGS0 (/etc/inittab only
   spawns one on ttyS3), so the shell has to be started here. */
void ConnectivityMenu::activateTty()
{
#ifdef VARIOQT_DESKTOP
    Warning::showWarning(tr("TTY mode"), tr("Unavailable on desktop"), 2);
#else
    const QString port = QStringLiteral("/dev/ttyGS0");

    /* The latch only covers this session. VarioQt gets restarted by S90varioqt
       on a crash, and the console shell outlives it — so without the port check
       a second activation would leave two shells fighting over the same tty. */
    if(ApplicationManager::instance().getTtyMode() || QFile::exists(port))
    {
        Warning::showWarning(tr("TTY error"), tr("Active"), 1);
        return;
    }

    if(QProcess::execute("modprobe", QStringList() << "g_serial") != 0)
    {
        // Most likely the UDC is already claimed by another gadget.
        qWarning()<<"activateTty: modprobe g_serial failed";
        Warning::showWarning(tr("TTY mode"), tr("Load failed"), 5);
        return;
    }

    // The port normally exists the moment modprobe returns, but it is created
    // as a side effect of module init, so don't race it.
    QElapsedTimer waited;
    waited.start();
    while(!QFile::exists(port) && waited.elapsed() < 2000)
        QThread::msleep(50);

    if(!QFile::exists(port))
    {
        qWarning()<<"activateTty:"<<port<<"never appeared";
        Warning::showWarning(tr("TTY mode"), tr("No port"), 5);
        return;
    }

    /* Each shell is put in its own session so that ttyGS0 becomes its
       controlling terminal — without that there is no job control and Ctrl-C is
       dead. The loop hands out a fresh shell after the cable is unplugged, or
       after the user types exit; the sleep keeps that from spinning while no
       host is attached.

       env -i drops the environment VarioQt happens to be carrying (Qt platform
       plugin, whatever started it) instead of leaking it into the console. A
       login shell then sources /etc/profile for a sane PATH, and TERM has to be
       set here because no getty is involved to do it — curses programs such as
       nmtui refuse to start without it. */
    const QString console = "while true; do "
                            "setsid sh -c 'exec env -i "
                            "TERM=vt100 HOME=/root USER=root LOGNAME=root SHELL=/bin/sh "
                            "/bin/sh -l </dev/ttyGS0 >/dev/ttyGS0 2>&1'; "
                            "sleep 1; "
                            "done";

    if(!QProcess::startDetached("/bin/sh", QStringList() << "-c" << console))
    {
        qWarning()<<"activateTty: could not start the console shell";
        Warning::showWarning(tr("TTY mode"), tr("Shell failed"), 5);
        return;
    }

    ApplicationManager::instance().setTtyMode(true);
    Warning::showWarning(tr("TTY mode"), tr("ACTIVATED"), 5);
#endif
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
