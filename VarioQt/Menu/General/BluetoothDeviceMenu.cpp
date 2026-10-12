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

#include "BluetoothDeviceMenu.h"

#include <qbluetoothaddress.h>
#include <qbluetoothdevicediscoveryagent.h>
#include <qbluetoothlocaldevice.h>
#include <QDebug>
#include "Application/VarioQSettings.h"

#include "Ui/Warning.h"
#include "MenuDialog.h"
#include "BluetoothMenu.h"
#include "Hardware/BTUtil.h"
#include "Connectivity/NetStatsManager.h"

enum
{
    BTDeviceActionMenuPair,
    BTDeviceActionMenuConnect,
    BTDeviceActionMenuRemove,
    BTDeviceActionMenuSetAsRemote,
    BTDeviceActionMenuBack
};

BluetoothDeviceMenu::BluetoothDeviceMenu(MenuListModel *parentMenu, QObject *parent, QString BTMAC)
    : MenuListModel(parentMenu, parent), mLocalDevice(new QBluetoothLocalDevice(this)), mDevice(BTMAC)
{
    connect(mLocalDevice, SIGNAL(pairingFinished(QBluetoothAddress,QBluetoothLocalDevice::Pairing))
            , this, SLOT(pairingDone(QBluetoothAddress,QBluetoothLocalDevice::Pairing)));
    mParentMenuP = parentMenu;
}

BluetoothDeviceMenu::~BluetoothDeviceMenu()
{
}

int BluetoothDeviceMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 5;
}

const QString BluetoothDeviceMenu::captionForIndex(int index) const
{
    switch(index) {

    case BTDeviceActionMenuPair:
        return QString(tr("Pair"));

    case BTDeviceActionMenuConnect:
        return QString(tr("Connect"));

    case BTDeviceActionMenuRemove:
        return QString(tr("Remove"));

    case BTDeviceActionMenuSetAsRemote:
        return QString(tr("Set as remote"));

    case BTDeviceActionMenuBack:
        return QString(tr("Back"));
    default:
        return QString();
    }
}

void BluetoothDeviceMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

MenuListModel::MenuType BluetoothDeviceMenu::typeForIndex(int index) const
{
    switch (index) {
    case BTDeviceActionMenuBack:
        return Back;
    default:
        return Choice;
    }
}

void BluetoothDeviceMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
#ifdef VARIOQT_DESKTOP
    Q_UNUSED(index);
    Q_UNUSED(menuDialog);
    Warning::showWarning(tr("Bluetooth"), tr("Unavailable on desktop"), 2);
#else
    Q_UNUSED ( menuDialog )
    switch (index) {
    case BTDeviceActionMenuPair:
    {
        QBluetoothAddress address (mDevice);
        mLocalDevice->requestPairing(address, QBluetoothLocalDevice::AuthorizedPaired);
        Warning::showWarning(tr("INFO"),tr("Pair started"),1);
        break;
    }
    case BTDeviceActionMenuConnect:
    {
        // Internet through this phone's Bluetooth tethering. Remember it as the
        // phone to try first whenever there is no connection.
        BnepTether &tether = NetStatsManager::instance().tether();
        BnepTether::setPreferredAddress(mDevice);
        connect(&tether, &BnepTether::connectResult,
                this, &BluetoothDeviceMenu::tetherResult, Qt::UniqueConnection);
        tether.connectTo(mDevice);
        Warning::showWarning(tr("INFO"),tr("Connecting..."),1);
        break;
    }
    case BTDeviceActionMenuRemove:
    {
        QBluetoothAddress address (mDevice);
        mLocalDevice->requestPairing(address, QBluetoothLocalDevice::Unpaired);
        BTUtil::removeBTEntry(mDevice);

        Warning::showWarning(tr("INFO"),tr("Device removed"),1);
        ((BluetoothMenu *)mParentMenuP)->resetList();
        break;
    }
    case BTDeviceActionMenuSetAsRemote:
    {
        VarioQSettings settings;
        settings.setValue("remoteAddr",mDevice);
        Warning::showWarning(tr("INFO"),tr("Remote set"),1);
        break;
    }
    }
#endif
}

void BluetoothDeviceMenu::tetherResult(bool ok, const QString &, const QString &)
{
    if (ok)
        Warning::showWarning(tr("INFO"),tr("Tether OK"),2);
    else
        Warning::showWarning(tr("ERROR"),tr("Tether failed"),2);
}

MenuListModel* BluetoothDeviceMenu::modelForIndex(int index)
{
    switch(index) {

    }
    return nullptr;
}

const QString BluetoothDeviceMenu::descAtIndex(int index) const
{
    switch(index) {
    default:
        return QString();
    }
}

void BluetoothDeviceMenu::pairingDone(const QBluetoothAddress &address, QBluetoothLocalDevice::Pairing pairing)
{
    Q_UNUSED ( address )
    if (pairing == QBluetoothLocalDevice::Paired || pairing == QBluetoothLocalDevice::AuthorizedPaired )
    {
        Warning::showWarning(tr("INFO"),tr("Device paired"),1);
    }
    else
    {
        Warning::showWarning(tr("INFO"),tr("Device unpaired"),1);
    }
}
