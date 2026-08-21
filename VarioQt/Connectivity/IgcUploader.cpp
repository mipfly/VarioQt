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

namespace
{
// A stalled transfer fails with an error instead of hanging the upload for good.
const int TransferTimeoutMs = 180000;

QHttpPart textPart(const QString &name, const QString &value)
{
    QHttpPart part;
    part.setHeader(QNetworkRequest::ContentDispositionHeader,
                   QVariant(QString("form-data; name=\"%1\"").arg(name)));
    part.setBody(value.toUtf8());
    return part;
}
}

IGCUploader::IGCUploader(QObject *parent) : QObject(parent)
{
    init();
}

IGCUploader::IGCUploader(QString filename, QString userId, QString userKey, QObject *parent) : QObject(parent)
{
    setFilename(filename);
    setUserId(userId);
    setUserKey(userKey);
    init();
}

void IGCUploader::init()
{
    connect(&mInternetExistsWtcher,SIGNAL(finished()),this,SLOT(internetExistsFinished()));
    mManager = new QNetworkAccessManager();
    connect(mManager,SIGNAL(finished(QNetworkReply*)),this,SLOT(managerFinished(QNetworkReply*)),Qt::UniqueConnection);
    // Old-style connect with the wrong signature: this never bound, so TLS
    // problems on the https host were reported by nothing at all.
    connect(mManager,&QNetworkAccessManager::sslErrors,this,&IGCUploader::managerSslError,Qt::UniqueConnection);
}

void IGCUploader::fail(const QString &shortMsg, const QString &detail)
{
    qDebug()<<"IGC upload: FAILED -"<<shortMsg<<"-"<<detail;
    emit message(shortMsg,tr("ERROR"));
    mUploadInProgress = false;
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
        qDebug()<<"IGC upload: start, file ="<<mFilename
                <<"id ="<<mUserId
                <<"key set ="<<!mUserKey.isEmpty()
                <<"xcontest ="<<mFwToXcContest;
        emit progress(tr("Checking net"));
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
        fail(tr("No file"),tr("cannot find %1 (cwd %2)").arg(mFilename).arg(QDir::currentPath()));
        return;
    }

    if(mUserId.isEmpty() || mUserKey.isEmpty())
    {
        fail(tr("Not paired"),tr("no account id/key stored on the instrument"));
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

    qDebug()<<"IGC upload: validating ("<<file.size()<<"bytes )"<<url;
    emit progress(tr("Validating"));
    mRequest.setUrl(QUrl(url));
    mRequest.setTransferTimeout(TransferTimeoutMs);
    mManager->get(mRequest);
}

/* Send the file as multipart/form-data through Qt, with the same field names the
   server expects (igc/id/key/uploadXcontest). This used to shell out to curl,
   which simply is not installed on the instrument: the shell answered 127, the
   empty output parsed as "no result code", and the upload died without a word. */
void IGCUploader::startUpload()
{
    QFile *file = new QFile(mFilename);
    if(!file->open(QIODevice::ReadOnly))
    {
        const QString err = file->errorString();
        delete file;
        fail(tr("No file"),tr("cannot read %1: %2").arg(mFilename).arg(err));
        return;
    }

    QHttpMultiPart *multiPart = new QHttpMultiPart(QHttpMultiPart::FormDataType);

    QHttpPart igcPart;
    igcPart.setHeader(QNetworkRequest::ContentDispositionHeader,
                      QVariant(QString("form-data; name=\"igc\"; filename=\"%1\"")
                               .arg(QFileInfo(*file).fileName())));
    igcPart.setHeader(QNetworkRequest::ContentTypeHeader,QVariant("application/octet-stream"));
    igcPart.setBodyDevice(file);
    file->setParent(multiPart);          // freed with the multipart
    multiPart->append(igcPart);

    multiPart->append(textPart("id",mUserId));
    multiPart->append(textPart("key",mUserKey));
    if(mFwToXcContest)
        multiPart->append(textPart("uploadXcontest","1"));

    const QString url = NetUtils::host+"uploadIgc";
    QNetworkRequest request{QUrl(url)};
    request.setTransferTimeout(TransferTimeoutMs);

    qDebug()<<"IGC upload: posting"<<mFilename<<"("<<file->size()<<"bytes ) to"<<url;
    emit progress(tr("Sending..."));

    mUploadReply = mManager->post(request,multiPart);
    multiPart->setParent(mUploadReply);  // freed with the reply

    connect(mUploadReply,&QNetworkReply::uploadProgress,this,
            [](qint64 sent, qint64 total){ qDebug()<<"IGC upload: sent"<<sent<<"of"<<total; });
}


void IGCUploader::managerFinished(QNetworkReply *reply)
{
    reply->deleteLater();

    const int httpCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    // Both stages share one manager, so route on which reply came back.
    if(reply == mUploadReply)
    {
        mUploadReply = nullptr;
        handleUploadReply(reply,httpCode);
        return;
    }

    handleValidateReply(reply,httpCode);
}

void IGCUploader::handleValidateReply(QNetworkReply *reply, int httpCode)
{
    if (reply->error()) {
        fail(tr("Net err %1").arg(reply->error()),
             tr("validateIgc: %1 (http %2)").arg(reply->errorString()).arg(httpCode));
        return;
    }
    QString replyStr = reply->readLine();
    qDebug()<<"IGC upload: validateIgc replied"<<replyStr<<"http"<<httpCode;
    bool ok;
    int resultCode = replyStr.trimmed().toInt(&ok);
    if(!ok)resultCode = -1;

    if(resultCode == -1)
    {
        fail(tr("Bad reply"),tr("validateIgc did not return a number: %1").arg(replyStr.trimmed()));
        return;
    }
    if(resultCode == 1)
    {
        fail(tr("Rejected"),tr("validateIgc code 1 (server refused the file)"));
        return;
    }
    if(resultCode == 2)
    {
        fail(tr("Not paired"),tr("validateIgc code 2 (id/key not accepted)"));
        return;
    }
    if(resultCode == 3)
    {
        fail(tr("File exists"),tr("validateIgc code 3 (already on the server)"));
        return;
    }
    if(resultCode == 4)
    {
        fail(tr("No space"),tr("validateIgc code 4 (account out of space)"));
        return;
    }

    if(resultCode == 0)
    {
        //if all is ok
        QFile file(mFilename);
        if(!file.exists())
        {
            fail(tr("No file"),tr("%1 disappeared after validation").arg(mFilename));
            return;
        }

        qDebug()<<"IGC upload: validated";
        startUpload();
        return;
    }

    // Anything the server invents later used to drop out of here in silence.
    fail(tr("Code %1").arg(resultCode),tr("validateIgc returned an unknown code"));
}

void IGCUploader::managerSslError(QNetworkReply *reply, const QList<QSslError> &errors)
{
    Q_UNUSED ( reply )
    // Don't abort: leaving the reply alone lets it fail normally, so
    // managerFinished can report the actual TLS error instead of a cancel.
    for(const QSslError &e : errors)
        qDebug()<<"IGC upload: SSL error -"<<e.errorString();
}


void IGCUploader::internetExistsFinished()
{
    if(mInternetExistsFuture.result() == true)
        checkUpload();
    else
        fail(tr("No Internet"),tr("ping to %1 failed").arg(NetUtils::hostNoHttp));
}

void IGCUploader::handleUploadReply(QNetworkReply *reply, int httpCode)
{
    const QString body = QString::fromUtf8(reply->readAll()).trimmed();

    qDebug()<<"IGC upload: uploadIgc finished, http ="<<httpCode
            <<"error ="<<reply->error()
            <<"body ="<<body;

    if(reply->error())
    {
        /* Report the HTTP status when there is one. reply->error() is a Qt enum
           -- a 500 from the server shows up there as 401, which reads like an
           authentication problem and sends the search off in the wrong
           direction entirely. */
        const QString what = httpCode > 0 ? tr("HTTP %1").arg(httpCode)
                                          : tr("Net err %1").arg(reply->error());
        fail(what,
             tr("uploadIgc: %1 (http %2) %3").arg(reply->errorString()).arg(httpCode).arg(body));
        return;
    }

    bool ok = false;
    const int retCode = body.section('\n',0,0).trimmed().toInt(&ok);
    if(!ok)
    {
        fail(tr("Bad reply"),tr("uploadIgc did not return a number (http %1): %2").arg(httpCode).arg(body));
        return;
    }

    if(retCode == 0 || retCode == 11)
    {
        emit message(tr("File Sent"),tr("INFO"));
        mUploadInProgress = false;
        return;
    }
    if(retCode == 10)
    {
        fail(tr("Not Responding"),tr("uploadIgc code 10"));
        return;
    }
    if(retCode == 12)
    {
        fail(tr("Duplicate"),tr("uploadIgc code 12"));
        return;
    }
    if(retCode == 13)
    {
        fail(tr("No Profile"),tr("uploadIgc code 13"));
        return;
    }
    if(retCode == 14)
    {
        // The server refused the upload: past its size limit, or truncated.
        fail(tr("Too large"),tr("uploadIgc code 14: the server rejected the file"));
        return;
    }

    fail(tr("Code %1").arg(retCode),tr("uploadIgc returned an unknown code"));
}
