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

#include "AccountConnectionManager.h"
#include <QtNetwork>
#include <QString>

#include "NetUtils.h"
#include "Application/VarioQSettings.h"


QString AccountConnectionManager::mAccountKey = "";
QString AccountConnectionManager::mAccountId = "";

AccountConnectionManager::AccountConnectionManager(QObject *parent) : QObject(parent)
{
    mManager = new QNetworkAccessManager();
    connect(mManager,SIGNAL(finished(QNetworkReply*)),this,SLOT(managerFinished(QNetworkReply*)),Qt::UniqueConnection);
    connect(mManager, &QNetworkAccessManager::sslErrors,
            [](QNetworkReply *, const QList<QSslError> &errors) {
                for (const QSslError &e : errors)
                    qDebug() << "SSL error:" << e.errorString();
            });

    VarioQSettings settings;
    mAccountId = settings.value("AccountConnectionManager/accountId").toString();
    mAccountKey = settings.value("AccountConnectionManager/accountKey").toString();
}

void AccountConnectionManager::connectAccount(int pin)
{
    QString url = NetUtils::host+"pairconnect?pairCode=";
    url+=QString::number(pin);
    qDebug()<<url;
    mRequest.setUrl(QUrl(url));
    mManager->get(mRequest);
}

void AccountConnectionManager::managerFinished(QNetworkReply *reply)
{
    if (reply->error()) {
        emit pairFinished(false);
        qDebug() << reply->errorString();
        return;
    }

    QString answer = reply->readLine();
    answer = answer.remove('\n');
    qDebug()<<"Answer="<<answer;
    if(answer != "ok")
    {
        emit pairFinished(false);
    }
    else
    {
        QString key = reply->readLine();
        key = key.remove('\n');
        QString id = reply->readLine();

        setAccountId(id);
        setAccountKey(key);

        qDebug()<<"id="<<id;
        qDebug()<<"key="<<key;

        emit pairFinished(true);
    }
    reply->deleteLater();
}

QString AccountConnectionManager::accountId()
{
    if(mAccountId == "")
    {
        VarioQSettings settings;
        mAccountId = settings.value("AccountConnectionManager/accountId").toString();
    }
    return mAccountId;
}

void AccountConnectionManager::setAccountId(const QString &accountId)
{
    mAccountId = accountId;
    VarioQSettings settings;
    settings.setValue("AccountConnectionManager/accountId",mAccountId);
}

QString AccountConnectionManager::accountKey()
{
    if(mAccountKey == "")
    {
        VarioQSettings settings;
        mAccountKey = settings.value("AccountConnectionManager/accountKey").toString();
    }
    return mAccountKey;
}

void AccountConnectionManager::setAccountKey(const QString &value)
{
    mAccountKey = value;
    VarioQSettings settings;
    settings.setValue("AccountConnectionManager/accountKey",mAccountKey);
}

