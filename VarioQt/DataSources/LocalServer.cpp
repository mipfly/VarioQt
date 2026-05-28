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
#include <QtNetwork/QLocalSocket>
#include <QFileInfo>>

void LocalServerConnection::sendMessage(QByteArray msg)
{
    m_socket->write(msg);
    m_socket->flush();
}

void LocalServerConnection::pushFakeData(QString msg)
{
    emit dataReady(msg);
}

void LocalServerConnection::setActive(bool newActive)
{
    mActive = newActive;
}

LocalServerConnection::LocalServerConnection(QString socketName, QObject *parent) : QObject(parent)
{
    m_socket = new QLocalSocket(this);
    m_socket->abort();
    m_socket->connectToServer(socketName);

    // Wait for connection with timeout (e.g., 1000ms)
    if (!m_socket->waitForConnected(1000)) {
        qDebug() << "Failed to connect to" << socketName
                 << "Error:" << m_socket->errorString()
                 << "Error code:" << m_socket->error();
    } else {
        qDebug() << "Successfully connected to" << socketName;
    }

    connect(m_socket, SIGNAL(readyRead()), this, SLOT(readData()));
    qDebug() << "#######Setup done!" << socketName;
}

void LocalServerConnection::readData()
{
    while(m_socket->canReadLine())
    {
        QByteArray buffer = m_socket->readLine();
        //qDebug()<<buffer;
        if(mActive) emit dataReady(QString(buffer));
    }
}
