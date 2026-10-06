#ifndef BLUETOOTHDEVICEMENU_H
#define BLUETOOTHDEVICEMENU_H
#include <qbluetoothlocaldevice.h>

#include "MenuListModel.h"
#include <QList>
#include <QString>

QT_FORWARD_DECLARE_CLASS(QBluetoothDeviceDiscoveryAgent)
QT_FORWARD_DECLARE_CLASS(QBluetoothDeviceInfo)

QT_USE_NAMESPACE

class BluetoothDeviceMenu : public MenuListModel
{
    Q_OBJECT
public:
    BluetoothDeviceMenu(MenuListModel *parentMenu = nullptr, QObject *parent = Q_NULLPTR, QString BTMAC="");
    ~BluetoothDeviceMenu() Q_DECL_OVERRIDE;

    int rowCount(const QModelIndex &parent) const Q_DECL_OVERRIDE;
    const QString captionForIndex(int index) const Q_DECL_OVERRIDE;
    void before(MenuDialog &menuDialog) Q_DECL_OVERRIDE;
    MenuType typeForIndex(int index) const Q_DECL_OVERRIDE;

    MenuListModel *modelForIndex(int index) Q_DECL_OVERRIDE;

    const QString descAtIndex(int index)const Q_DECL_OVERRIDE;
    void execAtIndex(int index, MenuDialog &menuDialog);
private:
    QBluetoothLocalDevice *mLocalDevice;
    QString mDevice;
    MenuListModel *mParentMenuP;

public slots:
    void pairingDone(const QBluetoothAddress&, QBluetoothLocalDevice::Pairing);
    void tetherResult(bool ok, const QString &address, const QString &detail);
};
#endif // BLUETOOTHDEVICEMENU_H
