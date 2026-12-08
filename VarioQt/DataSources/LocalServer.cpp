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

#include "LocalServer.h"
#include "Avionics/FlightDataSession.h"
#include <QtNetwork/QLocalSocket>
#include <QFileInfo>
#include <QTimer>
#include <QThread>
#if defined(VARIOQT_DESKTOP_SIMULATOR) || defined(VARIOQT_DESKTOP)
#include "Desktop/SimulatorFlightInput.h"
#endif

void LocalServerConnection::sendMessage(QByteArray msg)
{
#ifdef VARIOQT_DESKTOP
    Q_UNUSED(msg); // Desktop never commands the instrument logger.
#else
    m_socket->write(msg);
    m_socket->flush();
#endif
}

void LocalServerConnection::pushFakeData(QString msg)
{
#if defined(VARIOQT_DOCSHOOTER) || defined(LOCAL_REPLAY)
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
    if (QThread::currentThread() != thread()) {
        // Preserve the legacy developer worker at boot without reading mutable
        // generation off-thread or restamping its queued text on arrival.
        const FlightAcquisitionItem item{{FlightSourceOrigin::Live, 0}, msg, mChannel};
        QTimer::singleShot(0, this, [this, item] {
            if (!mRouter || !mRouter->accepts(item.token, FlightDataRouter::Field::Fix)) return;
            PublicationScope scope(mRouter.data());
            emit acquisitionReady(item);
            if (mRouter) emit dataReady(item.line);
        });
        return;
    }
    if (!mRouter) return;
    PublicationScope scope(mRouter.data());
    emit acquisitionReady({mRouter->captureLiveReceipt(), msg, mChannel});
    if (mRouter) emit dataReady(msg);
#else
    Q_UNUSED(msg); // Fake acquisition is unavailable in production builds.
#endif
}

void LocalServerConnection::setActive(bool newActive)
{
    mActive = newActive;
}

LocalServerConnection::LocalServerConnection(QString socketName, QObject *parent, FlightDataRouter *router)
    : QObject(parent), mRouter(router ? router : &FlightDataRouter::instance()),
      mParticipant("socket-ingress:" + socketName),
      mChannel(socketName.endsWith("ServerGPS") ? FlightIngress::Receiver : FlightIngress::Vario)
{
    qRegisterMetaType<FlightAcquisitionItem>();
    mRouter->registerResetParticipant(mParticipant, this, [this](FlightDataRouter::Token token) {
        retireIngress(token); if (mRouter) mRouter->acknowledgeReset(mParticipant, token);
    });
    m_socket = new QLocalSocket(this);
    m_socket->abort();
#ifndef VARIOQT_DESKTOP
    m_socket->connectToServer(socketName);

    // Wait for connection with timeout (e.g., 1000ms)
    if (!m_socket->waitForConnected(1000)) {
        qDebug() << "Failed to connect to" << socketName
                 << "Error:" << m_socket->errorString()
                 << "Error code:" << m_socket->error();
    } else {
        qDebug() << "Successfully connected to" << socketName;
    }

#endif
    connect(m_socket, SIGNAL(readyRead()), this, SLOT(readData()));
#if defined(VARIOQT_DESKTOP_SIMULATOR) || defined(VARIOQT_DESKTOP)
    const QString injectedSocket = simulatorFlightSocket(socketName);
    if (!injectedSocket.isEmpty()) {
        observeSimulatorFlightInput(this, mRouter.data());
        connect(m_socket, &QLocalSocket::connected, this, [injectedSocket] {
            qInfo() << "SIM_FLIGHT_CONNECTED" << injectedSocket;
        });
        connect(m_socket, &QLocalSocket::errorOccurred, this,
                [this](QLocalSocket::LocalSocketError) { qWarning() << "SIM_FLIGHT_ERROR" << m_socket->errorString(); });
        connect(m_socket, &QLocalSocket::disconnected, this, [this] {
            mLines.retire(); qInfo() << "SIM_FLIGHT_DISCONNECTED no automatic reconnect";
        });
        // Asynchronous startup; all parsing and receipt stamping stays in readData.
        m_socket->connectToServer(injectedSocket, QIODevice::ReadOnly);
    }
#endif
    qDebug() << "#######Setup done!" << socketName;
}

void LocalServerConnection::retireIngress(FlightDataRouter::Token)
{
    // Drain Qt's socket backlog at the boundary without commanding the logger.
    // Any unfinished old line must retire through the next newline as well.
    mLines.append(m_socket->readAll());
    QByteArray discarded;
    while (mLines.takeLine(discarded)) {}
    mLines.retire();
}

void LocalServerConnection::readData()
{
    if (QThread::currentThread() != thread()) return;
    if (!mRouter || !mRouter->onOwnerThread() || mReading) return;
    mReading = true;
    struct ReadGuard { bool &flag; ~ReadGuard() { flag = false; } } guard{mReading};
    // Hold the entire readyRead fan-out, including compatibility listeners.
    PublicationScope scope(mRouter.data());
    do {
        const auto receipt = mRouter->captureLiveReceipt();
        if (mLines.empty()) mLineToken = receipt;
        mLines.append(m_socket->readAll());
        QByteArray buffer;
        while (mLines.takeLine(buffer)) {
            if (mActive) {
                const QString line(buffer);
                emit acquisitionReady({mLineToken, line, mChannel});
                if (!mRouter) return;
                emit dataReady(line);
            }
            if (!mRouter) return;
            mLineToken = receipt;
        }
        // A reentrant readyRead was deferred by mReading; consume its bytes now.
    } while (m_socket->bytesAvailable() > 0);
}
