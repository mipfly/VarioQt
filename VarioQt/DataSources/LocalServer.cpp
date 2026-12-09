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

bool LocalServerConnection::sendMessage(QByteArray msg)
{
#ifdef VARIOQT_DESKTOP
    Q_UNUSED(msg); // Desktop never commands the instrument logger.
    return false;
#else
    if (!m_socket || m_socket->state() != QLocalSocket::ConnectedState) {
        qWarning() << "Logger socket unavailable for command" << mName;
        return false;
    }
    const qint64 written = m_socket->write(msg);
    if (written != msg.size()) {
        qWarning() << "Failed to write complete command to" << mName << written << msg.size();
        return false;
    }
    m_socket->flush();
    return m_socket->state() == QLocalSocket::ConnectedState;
#endif
}

LocalServerConnection::CommandResult LocalServerConnection::sendCommand(QByteArray msg)
{
#ifdef VARIOQT_DESKTOP
    Q_UNUSED(msg); // Desktop never commands the instrument logger.
    return CommandResult::NotConnected;
#else
    if (!m_socket || m_socket->state() != QLocalSocket::ConnectedState) {
        qWarning() << "Logger command not sent, socket unavailable" << mName;
        return CommandResult::NotConnected;
    }
    const qint64 written = m_socket->write(msg);
    if (written != msg.size()) {
        qWarning() << "Logger command write incomplete" << mName << written << msg.size();
        m_socket->abort(); // discard any queued fragment; the link recovers on its own
        return CommandResult::Uncertain;
    }
    m_socket->flush();
    if (m_socket->bytesToWrite() > 0) {
        qWarning() << "Logger command not fully flushed" << mName << m_socket->bytesToWrite();
        m_socket->abort();
        return CommandResult::Uncertain;
    }
    if (m_socket->state() != QLocalSocket::ConnectedState) {
        qWarning() << "Logger command link dropped during write" << mName;
        return CommandResult::Uncertain;
    }
    return CommandResult::Written;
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
    mName = socketName;
    mRetry.setSingleShot(true);
    connect(&mRetry, &QTimer::timeout, this, &LocalServerConnection::openLink);
    connect(m_socket, SIGNAL(readyRead()), this, SLOT(readData()));
#ifndef VARIOQT_DESKTOP
    bool injected = false;
#ifdef VARIOQT_DESKTOP_SIMULATOR
    injected = socketName == QLatin1String("/tmp/MipFlyLoggerServerGPS")
        && !qEnvironmentVariable("VARIOQT_SIM_FLIGHT_SOCKET").isEmpty();
#endif
    if (injected) {
        // Opened below, on the private simulator socket.
    } else if (mChannel == FlightIngress::Receiver || socketName.endsWith(QLatin1String("ServerCmd"))
               || socketName.endsWith(QLatin1String("ServerVario"))) {
        // Never blocks: an absent server is retried from the event loop. The Cmd and Vario
        // channels use the same recovery on their own sockets, each with its own timer and
        // back-off; reconnecting sends nothing (no queue, no replay, no configuration).
        mRecover = true;
        connect(m_socket, &QLocalSocket::stateChanged, this, &LocalServerConnection::linkStateChanged);
        openLink();
    } else {
    m_socket->connectToServer(socketName);

    // Wait for connection with timeout (e.g., 1000ms)
    if (!m_socket->waitForConnected(1000)) {
        qDebug() << "Failed to connect to" << socketName
                 << "Error:" << m_socket->errorString()
                 << "Error code:" << m_socket->error();
    } else {
        qDebug() << "Successfully connected to" << socketName;
    }
    }
#endif
#if defined(VARIOQT_DESKTOP_SIMULATOR) || defined(VARIOQT_DESKTOP)
    if (mChannel == FlightIngress::Receiver && socketName == QLatin1String("/tmp/MipFlyLoggerServerGPS")
            && !qEnvironmentVariable("VARIOQT_SIM_FLIGHT_SOCKET").isEmpty()) {
        observeSimulatorFlightInput(this, mRouter.data());
        connect(m_socket, &QLocalSocket::connected, this, [this] {
            qInfo() << "SIM_FLIGHT_CONNECTED" << m_socket->serverName();
        });
        connect(m_socket, &QLocalSocket::errorOccurred, this,
                [this](QLocalSocket::LocalSocketError) { qWarning() << "SIM_FLIGHT_ERROR" << m_socket->errorString(); });
        connect(m_socket, &QLocalSocket::disconnected, this, [] { qInfo() << "SIM_FLIGHT_DISCONNECTED"; });
        // Asynchronous startup; all parsing and receipt stamping stays in readData.
        mRecover = true;
        connect(m_socket, &QLocalSocket::stateChanged, this, &LocalServerConnection::linkStateChanged);
        openLink();
    }
#endif
    qDebug() << "#######Setup done!" << socketName;
}

LocalServerConnection::~LocalServerConnection()
{
    mRecover = false;
    mRetry.stop();
    m_socket->disconnect(this); // no state callbacks while being destroyed
}

void LocalServerConnection::setRetryIntervals(int firstMs, int maxMs)
{
    mFirstRetryMs = mNextRetryMs = firstMs;
    mMaxRetryMs = maxMs;
    if (mRetry.isActive()) mRetry.start(mNextRetryMs);
}

void LocalServerConnection::openLink()
{
    if (!mRecover || m_socket->state() != QLocalSocket::UnconnectedState) return;
    QString path = mName;
#ifdef VARIOQT_DESKTOP
    path = simulatorFlightSocket(mName); // the private socket is checked again every time
    if (!path.isEmpty()) m_socket->connectToServer(path, QIODevice::ReadOnly);
#else
#ifdef VARIOQT_DESKTOP_SIMULATOR
    if (mName == QLatin1String("/tmp/MipFlyLoggerServerGPS")
            && !qEnvironmentVariable("VARIOQT_SIM_FLIGHT_SOCKET").isEmpty()) {
        path = simulatorFlightSocket(mName);
        if (path.isEmpty()) { scheduleRetry(); return; }
        m_socket->connectToServer(path, QIODevice::ReadOnly);
    } else
#endif
    m_socket->connectToServer(path);
#endif
    if (m_socket->state() == QLocalSocket::UnconnectedState) scheduleRetry();
}

void LocalServerConnection::scheduleRetry()
{
    if (!mRecover || mRetry.isActive()) return;
    mRetry.start(mNextRetryMs);
    mNextRetryMs = qMin(mNextRetryMs * 2, mMaxRetryMs);
}

void LocalServerConnection::linkStateChanged(QLocalSocket::LocalSocketState state)
{
    if (state == QLocalSocket::ConnectedState) {
        mLinked = true;
        mRetry.stop();
        mNextRetryMs = mFirstRetryMs;
    } else if (state == QLocalSocket::UnconnectedState) {
        if (mLinked) {
            mLinked = false;
            mLines = AcquisitionLineBuffer(); // a partial line never joins the next connection
            emit linkLost();
        }
        scheduleRetry();
    }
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
