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

#include "IgcUploader.h"

#include "Connectivity/NetUtils.h"

IGCUploader::IGCUploader(QObject *parent) : QObject(parent)
{
    connect(&mInternetExistsWtcher,SIGNAL(finished()),this,SLOT(internetExistsFinished()));
    connect(&mIgcUploadWatcher,SIGNAL(finished()),this,SLOT(IGCUploadFinished()));
    mManager = new QNetworkAccessManager();
    connect(mManager,SIGNAL(finished(QNetworkReply*)),this,SLOT(managerFinished(QNetworkReply*)),Qt::UniqueConnection);
}

IGCUploader::IGCUploader(QString filename, QString userId, QString userKey, QObject *parent)
{
    Q_UNUSED ( parent )
    setFilename(filename);
    setUserId(userId);
    setUserKey(userKey);
    connect(&mInternetExistsWtcher,SIGNAL(finished()),this,SLOT(internetExistsFinished()));
    connect(&mIgcUploadWatcher,SIGNAL(finished()),this,SLOT(IGCUploadFinished()));
    mManager = new QNetworkAccessManager();
    connect(mManager,SIGNAL(finished(QNetworkReply*)),this,SLOT(managerFinished(QNetworkReply*)),Qt::UniqueConnection);
    connect(mManager,SIGNAL(sslErrors(QNetworkReply*)),this,SLOT(managerSslError(QNetworkReply*)),Qt::UniqueConnection);
}

IGCUploader::~IGCUploader()
{
    mManager->deleteLater();
}

void IGCUploader::setFilename(const QString &value)
{
    mFilename = value;
}

void IGCUploader::setUserId(const QString &value)
{
    mUserId = value;
}

void IGCUploader::setUserKey(const QString &value)
{
    mUserKey = value;
}

void IGCUploader::upload(bool fwToXcContest)
{
    mFwToXcContest = fwToXcContest;
    if(!mUploadInProgress)
    {
        mInternetExistsFuture = QtConcurrent::run(NetUtils::internetExists);
        mInternetExistsWtcher.setFuture(mInternetExistsFuture);
        mUploadInProgress = true;
    }
    else
    {
        emit message(tr("In progress!"),tr("ERROR"));
    }
}

void IGCUploader::checkUpload()
{
    QFile file(mFilename);
    if(!file.exists())
    {
        mUploadInProgress = false;
        return;
    }

    qint64 kSize = file.size()/1024;
    float sizeM = (float)kSize/1024;
    QString sizeStr = QString::number(sizeM,'f',2);

    QString url = NetUtils::host+"validateIgc?id=";
    url+=mUserId;
    url+="&name="+QFileInfo(file).fileName();
    url+="&key="+mUserKey;
    url+="&dimension="+sizeStr;

    if(mFwToXcContest)url+="&uploadXcontest=1";

    qDebug()<<url;
    mRequest.setUrl(QUrl(url));
    mManager->get(mRequest);
}


void IGCUploader::managerFinished(QNetworkReply *reply)
{
    reply->deleteLater();
    if (reply->error()) {
        qDebug() << reply->errorString();
        emit message(tr("Fail 8"),tr("ERROR"));
        mUploadInProgress = false;
        return;
    }
    QString replyStr = reply->readLine();
    qDebug()<<replyStr;
    bool ok;
    int resultCode = replyStr.toInt(&ok);
    if(!ok)resultCode = -1;

    if(resultCode == 1 || resultCode == -1)
    {
        emit message(tr("Fail 7"),tr("ERROR"));
        mUploadInProgress = false;
        return;
    }
    if(resultCode == 2)
    {
        emit message(tr("Not paired"),tr("ERROR"));
        mUploadInProgress = false;
        return;
    }
    if(resultCode == 3)
    {
        emit message(tr("File exists"),tr("ERROR"));
        mUploadInProgress = false;
        return;
    }
    if(resultCode == 4)
    {
        emit message(tr("No space"),tr("ERROR"));
        mUploadInProgress = false;
        return;
    }

    if(resultCode == 0)
    {
        //if all is ok
        QFile file(mFilename);
        if(!file.exists())
        {
            return;
        }
        QString url = NetUtils::host+"uploadIgc";

        mIgcUploadFuture = QtConcurrent::run(NetUtils::uploadFile,url,mFilename,mUserId,mUserKey,mFwToXcContest);
        mIgcUploadWatcher.setFuture(mIgcUploadFuture);
    }
}

void IGCUploader::managerSslError(QNetworkReply *reply)
{
    reply->abort();
    reply->deleteLater();
}


void IGCUploader::internetExistsFinished()
{
    if(mInternetExistsFuture.result() == true)
        checkUpload();
    else
    {
        emit message(tr("No Internet"),tr("ERROR"));
        mUploadInProgress = false;
    }
}

void IGCUploader::IGCUploadFinished()
{
    int retCode = mIgcUploadFuture.result();
    //qDebug()<<"retCode="<<retCode;
    if(retCode == 0 || retCode == 11)
        emit message(tr("File Sent"),tr("INFO"));
    if(retCode == 10)
        emit message(tr("Not Responding"),tr("ERROR"));
    if(retCode == 12)
        emit message(tr("Duplicate"),tr("ERROR"));
    if(retCode == 13)
        emit message(tr("No Profile"),tr("ERROR"));
    mUploadInProgress = false;
}
