/*
VarioQt
Copyright (C) 2019  SC TechSwarm SRL

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef WIFIDEVICEMENU_H
#define WIFIDEVICEMENU_H
#include "MenuListModel.h"
#include <QList>
#include <QPointer>
#include <QString>
#include <QTimer>

#include "Connectivity/Ssid.h"
#include "Connectivity/WifiService.h"

class Warning;

class WiFiDeviceMenu : public MenuListModel
{
    Q_OBJECT
public:
    WiFiDeviceMenu(MenuListModel *parentMenu = nullptr, QObject *parent = Q_NULLPTR);
    ~WiFiDeviceMenu() Q_DECL_OVERRIDE;
    int rowCount(const QModelIndex &parent) const Q_DECL_OVERRIDE;
    const QString captionForIndex(int index) const Q_DECL_OVERRIDE;
    void before(MenuDialog &menuDialog) Q_DECL_OVERRIDE;
    MenuType typeForIndex(int index) const Q_DECL_OVERRIDE;
    void execAtIndex(int index, MenuDialog &menuDialog) Q_DECL_OVERRIDE;
    MenuListModel *modelForIndex(int index) Q_DECL_OVERRIDE;
    const QString descAtIndex(int index)const Q_DECL_OVERRIDE;

private:
    /* Rows 0 and 1 are fixed; the networks follow. Returns nullptr for the fixed
       rows and for any index the current list no longer covers. */
    const Ssid *networkAt(int index) const;

    void stateChanged();
    void operationFinished(const QString &message);
    void poll();
    bool onScreen() const;

    void chooseAction(const Ssid &network);
    void connectTo(const Ssid &network, bool askForNewPassword);

    /* A message that stays while an operation runs. A button dismisses it; the
       operation goes on and the menu stays usable. */
    void showBusy(const QString &message);
    void closeBusy();
    /* Show the busy message if the operation was accepted, else say why not. */
    void started(bool accepted, const QString &message);

    bool askForPassword(const Ssid &network, QString &password) const;
    static void warn(const QString &message);

    static const int PollMs = 3000;   // cached list only: no sweep of the band

    WifiService          &mWiFi;
    QList<Ssid>           mNetworks;  // the rows currently in the model
    QPointer<MenuDialog>  mDialog;
    QPointer<Warning>     mBusy;
    QTimer                mPoll;
    bool                  mFirstScanDue = false;
};

#endif // WIFIDEVICE_H
