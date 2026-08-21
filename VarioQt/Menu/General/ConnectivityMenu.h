#ifndef CONNECTIVITYMENU_H
#define CONNECTIVITYMENU_H

#include "MenuListModel.h"
#include "Connectivity/Updater.h"
#include "Connectivity/AccountConnectionManager.h"

class ConnectivityMenu : public MenuListModel
{
    Q_OBJECT
public:
    ConnectivityMenu(MenuListModel *parentMenu = nullptr,
             QObject *parent = Q_NULLPTR);

    int rowCount(const QModelIndex &parent) const Q_DECL_OVERRIDE;
    MenuType typeForIndex(int index) const Q_DECL_OVERRIDE;
    void before(MenuDialog &menuDialog) Q_DECL_OVERRIDE;

    void execAtIndex(int index, MenuDialog &menuDialog) Q_DECL_OVERRIDE;
    MenuListModel* modelForIndex(int index) Q_DECL_OVERRIDE;

    const QString descAtIndex(int index) const Q_DECL_OVERRIDE;

protected:
    const QString captionForIndex(int index) const Q_DECL_OVERRIDE;
    enum
    {
        Bluetooth,
        Remote,
        Telemetry,
        LiveTrack,
        WiFi,
        Account,
        MassStorage,
        Tty,
        GpsStatus,
        MenuBack
    };

    enum ConnectivityMenuActions
    {
        ConnectivityMenuActionNothing,
        ConnectivityMenuActionConnect
    };

private:
    int mConnectivityMenuAction = 0;
    Updater mUpdater;
    AccountConnectionManager mAccountConnectionManager;

    void connectToAccount();
    void activateTty();
private slots:
    void internetAvailable(bool connected);
    void accountConnectionFinished(bool success);
};

#endif // CONNECTIVITYMENU_H
