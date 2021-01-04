#include "BluetoothPrometeusInterface.h"
#include <QDebug>

void BluetoothPrometeusInterface::startScan()
{
    if(!mDeviceFound)
    {
        mDeviceDiscoveryAgent->start(QBluetoothDeviceDiscoveryAgent::LowEnergyMethod);
    }
}

BluetoothPrometeusInterface::BluetoothPrometeusInterface(QObject *parent) : QObject(parent)
{
    return;
    mDeviceDiscoveryAgent = new QBluetoothDeviceDiscoveryAgent(this);
    mDeviceDiscoveryAgent->setLowEnergyDiscoveryTimeout(5000);

    connect(&mScanTime,SIGNAL(timeout()),this,SLOT(startScan()));

    connect(mDeviceDiscoveryAgent, &QBluetoothDeviceDiscoveryAgent::deviceDiscovered, this, &BluetoothPrometeusInterface::addDevice);
    mDeviceDiscoveryAgent->start(QBluetoothDeviceDiscoveryAgent::LowEnergyMethod);
    mScanTime.start(60000);
}

BluetoothPrometeusInterface::~BluetoothPrometeusInterface()
{
    delete mDeviceDiscoveryAgent;
}

bool BluetoothPrometeusInterface::connected()
{
    return mDeviceFound;
}

void BluetoothPrometeusInterface::addDevice(const QBluetoothDeviceInfo &device)
{
    //"{0000ffe0-0000-1000-8000-00805f9b34fb}" BT-TX
    //"{}"
    qDebug()<<device.name();
    if(device.name()=="Prometeus")
    {
        mDeviceDiscoveryAgent->stop();
        if(mControl != nullptr)
        {
            delete mControl;
            mControl = nullptr;
        }
        mControl = new QLowEnergyController(device.address(), this);
        mControl ->setRemoteAddressType(QLowEnergyController::PublicAddress);

        connect(mControl, SIGNAL(serviceDiscovered(QBluetoothUuid)),
                this, SLOT(serviceDiscovered(QBluetoothUuid)));
        connect(mControl, SIGNAL(connected()),
                this, SLOT(deviceConnected()));
        connect(mControl,SIGNAL(disconnected()),
                this,SLOT(deviceDisconnected()));
        connect(mControl, SIGNAL(error(QLowEnergyController::Error)),
                this, SLOT(controllerError(QLowEnergyController::Error)));
        connect(mControl, SIGNAL(discoveryFinished()),
                this, SLOT(serviceScanDone()));
        if(mControl->state() == QLowEnergyController::UnconnectedState)
            mControl->connectToDevice();
    }
}

void BluetoothPrometeusInterface::serviceScanDone(){

    qDebug() << "Connecting to UART service...";
    if(mService != nullptr)
    {
        delete mService;
        mService = nullptr;
    }
    mService = mControl->createServiceObject(QBluetoothUuid(QUuid(TXUUID)),this);
    if(!mService){
        qDebug() <<"UART service not found";
        return;
    }
    connect(mService, SIGNAL(characteristicChanged(QLowEnergyCharacteristic,QByteArray)),
            this, SLOT(updateData(QLowEnergyCharacteristic,QByteArray)));
    mService->discoverDetails();
}

void BluetoothPrometeusInterface::updateData(const QLowEnergyCharacteristic &c,const QByteArray &value)
{
    Q_UNUSED ( c )
    QString msg(value);
    if(msg.contains("\n"))
    {
        int newLineIndex = msg.indexOf("\n");
        emit newData(mMsg+msg.left(newLineIndex));
        qDebug()<<mMsg+msg.left(newLineIndex);
        mMsg = msg.right(msg.count()-newLineIndex-1);
    }
    else
        mMsg+=msg;
}

void BluetoothPrometeusInterface::serviceDiscovered(const QBluetoothUuid &gatt){
    qDebug()<<gatt;
    if(gatt==QBluetoothUuid(QUuid(TXUUID))){
        mDeviceFound =true;
        qDebug() << "UART service found!";
    }
}

void BluetoothPrometeusInterface::deviceConnected()
{
    qDebug() << "Device connected";
    mControl->discoverServices();
}

void BluetoothPrometeusInterface::deviceDisconnected()
{
    mDeviceFound = false;
}

void BluetoothPrometeusInterface::controllerError(QLowEnergyController::Error error)
{
    qDebug() << "Cannot connect to remote device.";
    qWarning() << "Controller Error:" << error;
}
