#ifndef BLUETOOTHMENU_H
#define BLUETOOTHMENU_H

#include <qbluetoothlocaldevice.h>
#include <QList>
#include <QString>

#include "MenuListModel.h"

QT_FORWARD_DECLARE_CLASS(QBluetoothDeviceDiscoveryAgent)
QT_FORWARD_DECLARE_CLASS(QBluetoothDeviceInfo)


class BluetoothMenu : public MenuListModel
{
    Q_OBJECT
public:
    BluetoothMenu(MenuListModel *parentMenu = nullptr,
             QObject *parent = Q_NULLPTR);

    int rowCount(const QModelIndex &parent) const Q_DECL_OVERRIDE;
    MenuType typeForIndex(int index) const Q_DECL_OVERRIDE;
    void before(MenuDialog &menuDialog) Q_DECL_OVERRIDE;

    void execAtIndex(int index, MenuDialog &menuDialog) Q_DECL_OVERRIDE;
    MenuListModel* modelForIndex(int index) Q_DECL_OVERRIDE;

    const QString descAtIndex(int index) const Q_DECL_OVERRIDE;

    ~BluetoothMenu();
    void resetList();

protected:
    const QString captionForIndex(int index) const Q_DECL_OVERRIDE;
    enum
    {
        BTDeviceMenuVisible,
        BTDeviceMenuScanning,
        BTDeviceMenuBack
    };

private:
    bool scanning = false;
    QBluetoothDeviceDiscoveryAgent *mDiscoveryAgent;
    QBluetoothLocalDevice *mLocalDevice;

    QList<QString> mDevices;
    QList<QString> mDeviceNames;

private slots:
    void hostModeStateChanged(QBluetoothLocalDevice::HostMode);
    void scanFinished();
    void addDevice(const QBluetoothDeviceInfo &info);
};

#endif // BLUETOOTHMENU_H
