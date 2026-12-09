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

#ifndef LOCALSERVER_H
#define LOCALSERVER_H

#include <QObject>
#include <QtNetwork/QLocalSocket>
#include <QTimer>
#include "Avionics/FlightDataRouter.h"

class LocalServerConnection : public QObject
{
    Q_OBJECT
private:
    QLocalSocket* m_socket;
    bool mActive = true;
    bool mReading = false;
    QPointer<FlightDataRouter> mRouter;
    QString mParticipant;
    FlightIngress mChannel;
    AcquisitionLineBuffer mLines;
    FlightDataRouter::Token mLineToken;
    void retireIngress(FlightDataRouter::Token token);
    // Automatic recovery: receiver (GPS), Cmd and Vario connections.
    QString mName;
    bool mRecover = false, mLinked = false;
    QTimer mRetry;
    int mFirstRetryMs = 1000, mMaxRetryMs = 5000, mNextRetryMs = 1000;
    void openLink();
    void scheduleRetry();
    void linkStateChanged(QLocalSocket::LocalSocketState state);
public:
    explicit LocalServerConnection(QString socketName, QObject *parent = nullptr,
                                   FlightDataRouter *router = nullptr);

    bool sendMessage(QByteArray msg);
    // Recording commands (Cmd channel). Written means the whole command was flushed to the
    // local socket: not that the logger processed it. NotConnected: nothing was written.
    // Uncertain: a short write, write error, unflushed remainder or a drop during the write;
    // the connection is then dropped so no fragment or queued command can join a later one.
    enum class CommandResult { Written, NotConnected, Uncertain };
    CommandResult sendCommand(QByteArray msg);
    bool isConnected() const { return m_socket && m_socket->state() == QLocalSocket::ConnectedState; }

    void pushFakeData(QString msg);

    void setActive(bool newActive);
    void setRetryIntervals(int firstMs, int maxMs); // tests shorten the waits
    bool retryPending() const { return mRetry.isActive(); }
    ~LocalServerConnection() override;

signals:
    void dataReady(QString data); // compatibility/physical diagnostics
    void acquisitionReady(FlightAcquisitionItem item);
    void linkLost(); // an established receiver or vario connection dropped

public slots:
    void readData();
};

#endif // LOCALSERVER_H
