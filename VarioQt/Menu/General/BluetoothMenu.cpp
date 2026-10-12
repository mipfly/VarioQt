#include "BluetoothMenu.h"

#include <qbluetoothaddress.h>
#include <qbluetoothdevicediscoveryagent.h>
#include <qbluetoothlocaldevice.h>
#include <QDebug>

#include "BluetoothDeviceMenu.h"
#ifdef VARIOQT_DESKTOP
#include "Ui/Warning.h"
#endif

BluetoothMenu::BluetoothMenu(MenuListModel *parentMenu,
                   QObject *parent) : MenuListModel(parentMenu, parent),
      mLocalDevice(new QBluetoothLocalDevice)
{
    mDiscoveryAgent = new QBluetoothDeviceDiscoveryAgent();

    connect(mLocalDevice, SIGNAL(hostModeStateChanged(QBluetoothLocalDevice::HostMode)),
            this, SLOT(hostModeStateChanged(QBluetoothLocalDevice::HostMode)));

    connect(mDiscoveryAgent, SIGNAL(deviceDiscovered(QBluetoothDeviceInfo)),
               this, SLOT(addDevice(QBluetoothDeviceInfo)));

    connect(mDiscoveryAgent, SIGNAL(finished()), this, SLOT(scanFinished()));

#ifndef VARIOQT_DESKTOP
    mDiscoveryAgent->start();
    scanning = true;
#endif
}

BluetoothMenu::~BluetoothMenu()
{
    delete mDiscoveryAgent;
}

void BluetoothMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

int BluetoothMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 3 + mDevices.count();
}

const QString BluetoothMenu::captionForIndex(int index) const
{
#ifdef VARIOQT_DESKTOP
    if (index == BTDeviceMenuBack) return QString(tr("Back"));
    return QString(tr("Bluetooth unavailable on desktop"));
#endif
    switch(index) {

    case BTDeviceMenuVisible:
    {
        if(mLocalDevice->hostMode() == QBluetoothLocalDevice::HostDiscoverable)
        {
            return QString(tr("Visible On"));
        }
        else
        {
            return QString(tr("Visible Off"));
        }
    }
    case BTDeviceMenuScanning:
    {
        if(scanning == true)
        {
            return QString(tr("Scan On"));
        }
        else
        {
            return QString(tr("Scan Off"));
        }
    }
    case BTDeviceMenuBack:
        return QString(tr("Back"));
    }

    if(index>BTDeviceMenuBack)
    {
        if(index-BTDeviceMenuBack-1<mDevices.count())return mDeviceNames[(index-BTDeviceMenuBack)-1];
        else return QString(tr("NULL"));
    }
    return QString();
}

MenuListModel::MenuType BluetoothMenu::typeForIndex(int index) const
{
    switch (index) {
    case BTDeviceMenuBack:
        return Back;
    case BTDeviceMenuVisible:
    case BTDeviceMenuScanning:
        return Choice;
    default:
        return List;
    }
}

void BluetoothMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
#ifdef VARIOQT_DESKTOP
    if (index == BTDeviceMenuBack) return;
    Q_UNUSED(menuDialog);
    Warning::showWarning(tr("Bluetooth"), tr("Unavailable on desktop"), 2);
#else
    Q_UNUSED ( menuDialog )
    switch (index) {
    case BTDeviceMenuVisible:
    {
        if(mLocalDevice->hostMode() == QBluetoothLocalDevice::HostDiscoverable)
        {
            mLocalDevice->setHostMode(QBluetoothLocalDevice::HostConnectable);
        }
        else
        {
            mLocalDevice->setHostMode(QBluetoothLocalDevice::HostDiscoverable);
        }
        emit dataChanged(QModelIndex(), QModelIndex());
        break;
    }
    case BTDeviceMenuScanning:
    {
        if(scanning == false)
        {
            scanning = true;
            mDiscoveryAgent->start();
        }
        else
        {
            scanning = false;
            mDiscoveryAgent->stop();
        }
        emit dataChanged(QModelIndex(), QModelIndex());
        break;
    }
    }
#endif
}

MenuListModel *BluetoothMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    if(index > BTDeviceMenuBack && index-BTDeviceMenuBack-1 < mDevices.count()) {
        return new BluetoothDeviceMenu(this,this,mDevices[(index-BTDeviceMenuBack)-1]);
    }
    return nullptr;
}

const QString BluetoothMenu::descAtIndex(int index) const
{
    switch(index) {
    case BTDeviceMenuVisible:
        return QString(tr("Set MipFly visibility over bluetooth for outside connectivity."));
    case BTDeviceMenuScanning:
        return QString(tr("Toggle BT devices scan mode."));
    case BTDeviceMenuBack:
        return QString(tr("BACK"));
    }

    //if still not returned we have devices
    if(index>BTDeviceMenuBack)
    {
        QString ret = "MAC: "+mDevices[(index-BTDeviceMenuBack)-1]+"\n";
        QBluetoothLocalDevice::Pairing pairingStatus = mLocalDevice->pairingStatus(QBluetoothAddress(mDevices[(index-BTDeviceMenuBack)-1]));
        if (pairingStatus == QBluetoothLocalDevice::Paired || pairingStatus == QBluetoothLocalDevice::AuthorizedPaired )
        {
            ret+=tr("paired");
        }
        else
        {
            ret+=tr("not paired");
        }
        return ret;
    }
    return QString();
}

void BluetoothMenu::resetList()
{
    mDevices.clear();
    mDeviceNames.clear();
}

void BluetoothMenu::hostModeStateChanged(QBluetoothLocalDevice::HostMode)
{
    emit dataChanged(QModelIndex(), QModelIndex());
}

void BluetoothMenu::scanFinished()
{
    scanning=false;
    emit dataChanged(QModelIndex(), QModelIndex());
}

void BluetoothMenu::addDevice(const QBluetoothDeviceInfo &info)
{
    QString label = QString("%1 %2").arg(info.address().toString()).arg(info.name());
    qDebug()<<label;

    int i = mDevices.indexOf(info.address().toString());

    if(i<0)
    {
        mDevices.append(info.address().toString());
        mDeviceNames.append(info.name());
    }
    else
    {
        //only the name may be different
        mDeviceNames[i] = info.name();
    }
    emit dataChanged(QModelIndex(), QModelIndex());
}
