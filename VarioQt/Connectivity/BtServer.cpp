#include "Avionics/FlightDataSession.h"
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

#include "BtServer.h"
#include "Ble/BleGattServer.h"
#include "Hardware/BTUtil.h"

#include <qbluetoothserver.h>
#include <qbluetoothsocket.h>
#include <qbluetoothlocaldevice.h>
#include <cmath>

#include "Nmea/NmeaUtil.h"

#include "Application/VarioQSettings.h"
#include "Avionics/AircraftManager.h"

static const QLatin1String serviceUuid("e8e10f95-1a70-4b27-9ccf-02010264e9c8");

BTServer::BTServer(QObject *parent)
    :   QObject(parent), rfcommServer(0)
{
    VarioQSettings settings;
    varioHz = settings.value("BtServer/VarioHz",5).toInt();
    gpsHz = settings.value("BtServer/GpsHz",1).toInt();

    mGpsEnabled = settings.value("BTServer/GpsEnabled",true).toBool();
    mPovEnabled = settings.value("BTServer/POVEnabled",true).toBool();
    mLk8ex1Enabled = settings.value("BTServer/LK8EX1Enabled",true).toBool();
    mLxwp0Enabled = settings.value("BTServer/LXWP0Enabled",true).toBool();
    mFanetPlusEnabled = settings.value("BTServer/FanetPlusEnabled",true).toBool();
    assesTelemetry();

    connect(&telemetryGPSTimer,&QTimer::timeout,this,&BTServer::telemetryGPSTimeout);
    if(gpsHz!=0)
        telemetryGPSTimer.start(1000/gpsHz);

    connect(&telemetryVarioTimer,&QTimer::timeout,this,&BTServer::telemetryVarioTimeout);
    if(varioHz!=0)
        telemetryVarioTimer.start(1000/varioHz);
}

BTServer::~BTServer()
{
    stopServer();
}

BTServer* BTServer::fab(QObject *parent)
{
    if(BTUtil::hciDeviceIsAvailable())
    {
        return new BTServer(parent);
    }
    return nullptr;
}

void BTServer::startServer(const QBluetoothAddress& localAdapter)
{
#ifdef VARIOQT_DESKTOP
    Q_UNUSED(localAdapter);
#else
    if (rfcommServer)
        return;

    BTUtil::setDeviceName("OneX");

    rfcommServer = new QBluetoothServer(QBluetoothServiceInfo::RfcommProtocol, this);
    connect(rfcommServer, SIGNAL(newConnection()), this, SLOT(clientConnected()));
    bool result = rfcommServer->listen(localAdapter);
    if (!result) {
        qWarning() << "Cannot bind chat server to" << localAdapter.toString();
        return;
    }

    QBluetoothServiceInfo::Sequence classId;

    classId << QVariant::fromValue(QBluetoothUuid(QBluetoothUuid::SerialPort));
    serviceInfo.setAttribute(QBluetoothServiceInfo::BluetoothProfileDescriptorList,
                             classId);

    classId.prepend(QVariant::fromValue(QBluetoothUuid(serviceUuid)));

    serviceInfo.setAttribute(QBluetoothServiceInfo::ServiceClassIds, classId);

    serviceInfo.setAttribute(QBluetoothServiceInfo::ServiceName, tr("Bt Chat Server"));
    serviceInfo.setAttribute(QBluetoothServiceInfo::ServiceDescription,
                             tr("Example bluetooth chat server"));
    serviceInfo.setAttribute(QBluetoothServiceInfo::ServiceProvider, tr("qt-project.org"));

    serviceInfo.setServiceUuid(QBluetoothUuid(serviceUuid));

    QBluetoothServiceInfo::Sequence publicBrowse;
    publicBrowse << QVariant::fromValue(QBluetoothUuid(QBluetoothUuid::PublicBrowseGroup));
    serviceInfo.setAttribute(QBluetoothServiceInfo::BrowseGroupList,
                             publicBrowse);

    QBluetoothServiceInfo::Sequence protocolDescriptorList;
    QBluetoothServiceInfo::Sequence protocol;
    protocol << QVariant::fromValue(QBluetoothUuid(QBluetoothUuid::L2cap));
    protocolDescriptorList.append(QVariant::fromValue(protocol));
    protocol.clear();
    protocol << QVariant::fromValue(QBluetoothUuid(QBluetoothUuid::Rfcomm))
             << QVariant::fromValue(quint8(rfcommServer->serverPort()));
    protocolDescriptorList.append(QVariant::fromValue(protocol));
    serviceInfo.setAttribute(QBluetoothServiceInfo::ProtocolDescriptorList,
                             protocolDescriptorList);

    serviceInfo.registerService(localAdapter);
#endif
}

void BTServer::stopServer()
{
    // Unregister service
    serviceInfo.unregisterService();

    // Close sockets
    qDeleteAll(clientSockets);

    // Close server
    delete rfcommServer;
    rfcommServer = 0;
}

void BTServer::sendMessage(const QString &message)
{
    if (!flightOutputAllowed()) return;
    if(mTelemetryEnabled)
    {
        QByteArray text = message.toUtf8();

        foreach (QBluetoothSocket *socket, clientSockets)
            socket->write(text);

        if(mBleServer)
            mBleServer->broadcast(message);
    }
}

void BTServer::setBleServer(BleGattServer *bleServer)
{
    mBleServer = bleServer;
}

bool BTServer::hasTelemetryClient() const
{
    return clientSockets.count() > 0 || (mBleServer && mBleServer->hasSubscribers());
}

void BTServer::fanetMessageReceived(QString message)
{
    if (!flightOutputAllowed()) return;
    if(hasTelemetryClient())
    {
        if(mFanetPlusEnabled)
        {
            sendMessage(message);
        }
    }
}

void BTServer::sendDebugMessage(const QString &message)
{
    // Debug text can itself contain flight coordinates/calculation results.
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
    if(!mTelemetryEnabled)
    {
        QByteArray text = (QString(message)+"\r\n").toUtf8();

        foreach (QBluetoothSocket *socket, clientSockets)
            socket->write(text);
    }
}

void BTServer::GPSNMEAReceived(QString msg)
{
    if (!flightOutputAllowed()) return;
    if(hasTelemetryClient())
    {
#ifdef GPS_PASS_ALL
        sendMessage(msg);
#else
        if(gpsHz != 0 && mGpsEnabled)
        {
            if(msg.startsWith("$GNRMC"))
            {
                GNRMCBuffer = msg;
            }
            if(msg.startsWith("$GNGGA"))
            {
                GNGGABuffer = msg;
            }
        }
#endif
    }
}

double BTServer::getSeaLevel(double pressure, double altitude) {
    return ((double) pressure
            / pow(1.0f - ((double) altitude / 44330.0f), 5.255f));
}

bool BTServer::getFanetPlusEnabled() const
{
    return mFanetPlusEnabled;
}

void BTServer::setFanetPlusEnabled(bool fanetPlusEnabled)
{
    mFanetPlusEnabled = fanetPlusEnabled;
    VarioQSettings settings;
    settings.setValue("BTServer/FanetPlusEnabled",fanetPlusEnabled);
}

bool BTServer::getGpsEnabled() const
{
    return mGpsEnabled;
}

void BTServer::setGpsEnabled(bool gpsEnabled)
{
    mGpsEnabled = gpsEnabled;
    VarioQSettings settings;
    settings.setValue("BTServer/GpsEnabled",gpsEnabled);
}

bool BTServer::getLxwp0Enabled() const
{
    return mLxwp0Enabled;
}

void BTServer::setLxwp0Enabled(bool lxwp0Enabled)
{
    mLxwp0Enabled = lxwp0Enabled;
    VarioQSettings settings;
    settings.setValue("BTServer/LXWP0Enabled",lxwp0Enabled);
}

bool BTServer::getLk8ex1Enabled() const
{
    return mLk8ex1Enabled;
}

void BTServer::setLk8ex1Enabled(bool lk8ex1Enabled)
{
    mLk8ex1Enabled = lk8ex1Enabled;
    VarioQSettings settings;
    settings.setValue("BTServer/LK8EX1Enabled",lk8ex1Enabled);
}

bool BTServer::getPovEnabled() const
{
    return mPovEnabled;
}

void BTServer::setPovEnabled(bool povEnabled)
{
    mPovEnabled = povEnabled;
    VarioQSettings settings;
    settings.setValue("BTServer/POVEnabled",povEnabled);
}

void BTServer::assesTelemetry()
{
    if(varioHz == 0 && gpsHz == 0)mTelemetryEnabled = false;
    else mTelemetryEnabled = true;
}

int BTServer::getGpsHz() const
{
    return gpsHz;
}

int BTServer::getVarioHz() const
{
    return varioHz;
}

void BTServer::setGpsHz(int value)
{
    VarioQSettings settings;
    gpsHz = value;
    settings.setValue("BtServer/GpsHz",value);
    assesTelemetry();

    telemetryGPSTimer.stop();
    if(gpsHz!=0)
        telemetryGPSTimer.start(1000/gpsHz);
}

void BTServer::setVarioHz(int value)
{
    VarioQSettings settings;
    varioHz = value;
    settings.setValue("BtServer/VarioHz",value);
    assesTelemetry();

    telemetryVarioTimer.stop();
    if(varioHz!=0)
        telemetryVarioTimer.start(1000/varioHz);
}

void BTServer::setVspeed(Speed vSpeed)
{
    if (!flightOutputAllowed()) return;
    mVertSpeed = vSpeed;
    mFreshVspeed = true;
}

void BTServer::setBaroHeight(Height baroHeightm)
{
    if (!flightOutputAllowed()) return;
    baroHeight = baroHeightm;
    mFreshBaroHeight = true;
}

void BTServer::setIASkmh(Speed speed)
{
    if (!flightOutputAllowed()) return;
    iaskmh = speed;
}

void BTServer::clientConnected()
{
    QBluetoothSocket *socket = rfcommServer->nextPendingConnection();
    if (!socket)
        return;

    connect(socket, SIGNAL(readyRead()), this, SLOT(readSocket()));
    connect(socket, SIGNAL(disconnected()), this, SLOT(clientDisconnected()));
    clientSockets.append(socket);
    emit clientConnected(socket->peerName());
}

void BTServer::clientDisconnected()
{
    QBluetoothSocket *socket = qobject_cast<QBluetoothSocket *>(sender());
    if (!socket)
        return;

    emit clientDisconnected(socket->peerName());

    clientSockets.removeOne(socket);

    socket->deleteLater();
}

void BTServer::readSocket()
{
    QBluetoothSocket *socket = qobject_cast<QBluetoothSocket *>(sender());
    if (!socket)
        return;

    while (socket->canReadLine()) {
        QByteArray line = socket->readLine().trimmed();
        emit messageReceived(socket->peerName(),
                             QString::fromUtf8(line.constData(), line.length()));
    }
}

void BTServer::telemetryGPSTimeout()
{
    if (!flightOutputAllowed()) return;
    if(hasTelemetryClient())
    {
        sendMessage(GNGGABuffer);
        sendMessage(GNRMCBuffer);
    }
}

void BTServer::telemetryVarioTimeout()
{
    if (!flightOutputAllowed() || !mFreshVspeed || !mFreshBaroHeight) return;
    if(hasTelemetryClient())
    {
        // The timer already fires at varioHz; send on every tick so the actual
        // telemetry rate matches the VarioHz setting (the old postscaler divided
        // it back down to 1 Hz regardless of the setting).
        if(varioHz != 0)
        {
            //$POV,E,2.15
            QString msg;

            if(mPovEnabled)
            {
                msg = "$POV,E,";
                msg+=QString::number((float)mVertSpeed.value());
                double pressure = getSeaLevel(1013.25,0-baroHeight.toMeters());
                msg+=",P,"+QString::number(pressure);
                msg = NmeaUtil::addChecksum(msg);
                msg+="\r\n";
                sendMessage(msg);
            }

            if(mLk8ex1Enabled)
            {
                double pressure = getSeaLevel(1013.25,0-baroHeight.toMeters());
                msg = "$LK8EX1,"+QString::number(pressure*100)+",";
                msg+=QString::number(baroHeight.toMeters())+","+QString::number(mVertSpeed.value() * 100)+
                        ",99,999,";
                msg = NmeaUtil::addChecksum(msg);
                msg+="\r\n";
                sendMessage(msg);
            }

            if(mLxwp0Enabled)
            {
                QString mps = QString::number(mVertSpeed.value(),'f',2);
                msg = "$LXWP0,N,"+QString::number(AircraftManager::instance().aircraft.airSpeed.tas().toKilometersPerHour())+","+ QString::number(baroHeight.toMeters()) +","+mps+","+mps+","+mps+","+mps+","+mps+","+mps+",,,,";
                msg = NmeaUtil::addChecksum(msg);
                msg+="\r\n";
                sendMessage(msg);
            }
        }
    }
}


void BTServer::resetFlightTelemetry()
{
    GNRMCBuffer.clear();
    GNGGABuffer.clear();
    mVertSpeed = Speed(0);
    baroHeight = Height(Distance::fromMeters(0));
    iaskmh = Speed(0);
    mFreshVspeed = mFreshBaroHeight = false;
    mFlightGeneration = FlightDataSession::instance().generation();
}

bool BTServer::flightOutputAllowed()
{
    const auto &session = FlightDataSession::instance();
    if (mFlightGeneration != session.generation()) resetFlightTelemetry();
    return session.allowsFlightSideEffects();
}
