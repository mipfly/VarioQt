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

#ifndef IGCUPLOADER_H
#define IGCUPLOADER_H

#include <QObject>
#include <QString>
#include <QFuture>
#include <QtCore>
#include <QtConcurrent/QtConcurrent>
#include <QtNetwork>

#include "Connectivity/NetUtils.h"

class IGCUploader : public QObject
{
    Q_OBJECT
public:
    explicit IGCUploader(QObject *parent = nullptr);
    IGCUploader(QString mFilename, QString mUserId, QString mUserKey, QObject *parent = nullptr);
    ~IGCUploader();

    void setFilename(const QString &value);

    void setUserId(const QString &value);

    void setUserKey(const QString &value);

    void upload(bool fwToXcContest);

signals:
    void message(QString msg,QString caption);
    void progress(QString step);

public slots:

private:
    bool mUploadInProgress = false;
    bool mFwToXcContest = false;
    QFuture<bool> mInternetExistsFuture;
    QFutureWatcher<bool> mInternetExistsWtcher;

    // The reply of the multipart POST, so managerFinished can tell it apart from
    // the validateIgc GET that shares the same QNetworkAccessManager.
    QNetworkReply *mUploadReply = nullptr;

    QString mFilename;
    QString mUserId;
    QString mUserKey;

    QNetworkAccessManager *mManager;
    QNetworkRequest mRequest;

    void init();
    void checkUpload();
    void startUpload();
    void handleValidateReply(QNetworkReply *reply, int httpCode);
    void handleUploadReply(QNetworkReply *reply, int httpCode);
    // Every failure exit goes through this: report it and clear the in-progress
    // flag, so a failed upload can never end silently or block the next try.
    void fail(const QString &shortMsg, const QString &detail);

private slots:
    void internetExistsFinished();
    void managerFinished(QNetworkReply *reply);
    void managerSslError(QNetworkReply *reply, const QList<QSslError> &errors);
};

#endif // IGCUPLOADER_H
