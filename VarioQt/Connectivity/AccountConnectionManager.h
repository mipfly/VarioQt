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

#ifndef ACCOUNTCONNECTIONMANAGER_H
#define ACCOUNTCONNECTIONMANAGER_H

#include <QObject>
#include <QtNetwork>
#include <QString>

class AccountConnectionManager : public QObject
{
    Q_OBJECT
public:
    explicit AccountConnectionManager(QObject *parent = 0);
    void connectAccount(int pin);

    static QString accountKey();
    static void setAccountKey(const QString &value);

    static QString accountId();
    static void setAccountId(const QString &accountId);

signals:
    void pairFinished(bool success);

public slots:

private slots:
    void managerFinished(QNetworkReply *reply);

private:
    QNetworkAccessManager *mManager;
    QNetworkRequest mRequest;

    static QString mAccountKey;
    static QString mAccountId;
};

#endif // ACCOUNTCONNECTIONMANAGER_H
