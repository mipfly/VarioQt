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

#ifndef CHATSERVER_H
#define CHATSERVER_H

#include <qbluetoothserviceinfo.h>
#include <qbluetoothaddress.h>

#include <QtCore/QObject>
#include <QtCore/QList>

#include "UnitsUtils/Speed.h"
#include "UnitsUtils/Height.h"
#include <QTimer>

QT_FORWARD_DECLARE_CLASS(QBluetoothServer)
QT_FORWARD_DECLARE_CLASS(QBluetoothSocket)

class BleGattServer;

QT_USE_NAMESPACE

class BTServer : public QObject
{
    Q_OBJECT
    explicit BTServer(QObject *parent = 0);
public:
    ~BTServer();
    static BTServer *fab(QObject *parent = 0);

    void startServer(const QBluetoothAddress &localAdapter = QBluetoothAddress());
    void stopServer();

    // Optional BLE peripheral that mirrors telemetry for iOS clients. When set,
    // every sentence sent over RFCOMM is also broadcast over BLE.
    void setBleServer(BleGattServer *bleServer);

    void setVarioHz(int value);

    void setGpsHz(int value);

    int getVarioHz() const;

    int getGpsHz() const;

    // Phase 3 may explicitly discard cached telemetry before changing source.
    void resetFlightTelemetry();

    void sendDebugMessage(const QString &message);
    bool getPovEnabled() const;
    void setPovEnabled(bool povEnabled);

    bool getLk8ex1Enabled() const;
    void setLk8ex1Enabled(bool lk8ex1Enabled);

    bool getLxwp0Enabled() const;
    void setLxwp0Enabled(bool lxwp0Enabled);

    bool getGpsEnabled() const;
    void setGpsEnabled(bool gpsEnabled);

    bool getFanetPlusEnabled() const;
    void setFanetPlusEnabled(bool fanetPlusEnabled);

public slots:
    void sendMessage(const QString &message);
    void fanetMessageReceived(QString message);

    void GPSNMEAReceived(QString msg);
    void setVspeed(Speed vSpeedCMPS);
    void setBaroHeight(Height baroHeightm);
    void setIASkmh(Speed speed);

signals:
    void messageReceived(const QString &sender, const QString &message);
    void clientConnected(const QString &name);
    void clientDisconnected(const QString &name);

private slots:
    void clientConnected();
    void clientDisconnected();
    void readSocket();
    void telemetryGPSTimeout();
    void telemetryVarioTimeout();

private:
    QBluetoothServer *rfcommServer;
    QBluetoothServiceInfo serviceInfo;
    BleGattServer *mBleServer = nullptr;
    QList<QBluetoothSocket *> clientSockets;
    Height baroHeight;
    Speed iaskmh = 0;
    double getSeaLevel(double pressure, double altitude);
    // True when a telemetry consumer is connected on either transport: a
    // classic RFCOMM socket or a subscribed BLE central.
    bool hasTelemetryClient() const;
    bool flightOutputAllowed();
    quint64 mFlightGeneration = 0;
    bool mFreshVspeed = true; // preserve original boot-LIVE behavior
    bool mFreshBaroHeight = true;
    QString GNRMCBuffer = "";
    QString GNGGABuffer = "";
    QTimer telemetryGPSTimer;
    QTimer telemetryVarioTimer;

    Speed mVertSpeed=Speed::BaseUnit(0);

    int varioHz = 1;
    int gpsHz = 1;
    bool mTelemetryEnabled = false;

    bool mPovEnabled;
    bool mLk8ex1Enabled;
    bool mLxwp0Enabled;
    bool mGpsEnabled;
    bool mFanetPlusEnabled;

    int varioPostscaleCounter=0;
    int gnrmcPostscalerCounter = 0;
    int gnggaPostscalerCounter = 0;

    void assesTelemetry();
};

#endif // CHATSERVER_H

