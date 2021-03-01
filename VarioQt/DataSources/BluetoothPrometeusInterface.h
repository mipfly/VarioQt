#ifndef BLUETOOTHPROMEREUSINTERFACE_H
#define BLUETOOTHPROMEREUSINTERFACE_H

#include <QBluetoothDeviceDiscoveryAgent>
#include <QBluetoothDeviceInfo>
#include <QLowEnergyController>
#include <QLowEnergyService>
#include <QTimer>

#include <QObject>

#define RXUUID ""
#define TXUUID "0000ffe0-0000-1000-8000-00805f9b34fb" //Module tx

class BluetoothPrometeusInterface : public QObject
{
    Q_OBJECT
    QBluetoothDeviceDiscoveryAgent *mDeviceDiscoveryAgent;
    QLowEnergyController *mControl = nullptr;
    QLowEnergyService *mService = nullptr;
    bool mDeviceFound = false;
    QTimer mScanTime;
    QString mMsg = "";
    explicit BluetoothPrometeusInterface(QObject *parent = nullptr);
public:
    static BluetoothPrometeusInterface* fab(QObject *parent = nullptr);
    ~BluetoothPrometeusInterface();
    bool connected();

signals:
    void dataReady(QString value);

public slots:
private slots:
    void addDevice(const QBluetoothDeviceInfo &device);
    void serviceDiscovered(const QBluetoothUuid &gatt);
    void deviceConnected();
    void deviceDisconnected();
    void controllerError(QLowEnergyController::Error error);
    void serviceScanDone();
    void updateData(const QLowEnergyCharacteristic &c, const QByteArray &value);
    void startScan();
};

#endif // BLUETOOTHLOWENERGY_H
