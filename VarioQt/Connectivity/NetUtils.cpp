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

#include "NetUtils.h"
#include <QThread>
#include <QString>
#include <QFile>
#include <QFileInfo>
#include <QUrl>
#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QSslError>
#include <QUdpSocket>
#include <QDateTime>
#include <sys/time.h>

#include "Utils/Exec.h"

#ifdef __ARMEL__
const QString NetUtils::host = "https://mipfly.com/";
#else
const QString NetUtils::host = "http://www.mipfly.com/";
#endif
const QString NetUtils::hostNoHttp = "mipfly.com";

NetUtils::NetUtils()
{

}

bool NetUtils::internetExists()
{
    QString cmd = "ping -c1 -s1 "+ hostNoHttp + " > /dev/null";
    if (system(qPrintable(cmd)))
    {
        //qDebug()<<"There is no internet connection";
        //QThread::sleep(1);
        return false;
    }
    else
    {
        //qDebug()<<"Internet connection available";
        //QThread::sleep(1);
        return true;
    }
}

static void downloadToFile(const QString &url, const QString &filePath)
{
    QNetworkAccessManager manager;
    QUrl qurl(url);
    QNetworkRequest request(qurl);
    QNetworkReply *reply = manager.get(request);

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        reply->abort();
        reply->deleteLater();
        return;
    }

    QObject::connect(reply, &QNetworkReply::readyRead, [&]() {
        file.write(reply->readAll());
    });

    QObject::connect(reply, &QNetworkReply::sslErrors,
        [](const QList<QSslError> &errors) {
            for (const QSslError &e : errors)
                qDebug() << "SSL error:" << e.errorString();
        });

    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();

    file.close();
    if (reply->error() != QNetworkReply::NoError) {
        qDebug() << "Download error:" << reply->errorString();
        file.remove();
    }
    reply->deleteLater();
}

void NetUtils::wgetNamed(QString url, QString path)
{
    downloadToFile(url, path + "/ui.zip");
}

void NetUtils::forceNtpUpdate()
{
    // SNTP (RFC 4330): 48-byte UDP exchange on port 123.
    // NTP epoch starts 1900-01-01; Unix epoch 1970-01-01 → 70 years = 2208988800 s.
    static const quint64 NTP_DELTA = 2208988800ULL;

    QUdpSocket sock;
    sock.connectToHost("pool.ntp.org", 123);
    if (!sock.waitForConnected(3000)) {
        qDebug() << "NTP: connect failed";
        return;
    }

    QByteArray req(48, 0);
    req[0] = 0x1B;  // LI=0, VN=3, Mode=3 (client)
    sock.write(req);

    if (!sock.waitForReadyRead(3000)) {
        qDebug() << "NTP: no response";
        return;
    }

    QByteArray resp = sock.readAll();
    if (resp.size() < 48) {
        qDebug() << "NTP: short response";
        return;
    }

    // Transmit timestamp is at bytes 40–43 (seconds, big-endian)
    quint32 ntpSecs = ((quint8)resp[40] << 24) | ((quint8)resp[41] << 16)
                    | ((quint8)resp[42] <<  8) |  (quint8)resp[43];
    quint64 unixSecs = ntpSecs - NTP_DELTA;

    struct timeval tv { (time_t)unixSecs, 0 };
    if (settimeofday(&tv, nullptr) == 0)
        qDebug() << "NTP: clock set to" << QDateTime::fromSecsSinceEpoch(unixSecs).toString();
    else
        qDebug() << "NTP: settimeofday failed (not root?)";
}

void NetUtils::wget(QString url, QString path)
{
    QString filename = QUrl(url).fileName();
    if (filename.isEmpty())
        filename = "download";
    downloadToFile(url, path + "/" + filename);
}

int NetUtils::uploadFile(QString url, QString path, QString usrId, QString usrKey, bool fwToXcContest)
{
    //curl -F "file=@localfile;filename=nameinpost" url.com
    QString cmd = "curl -F 'igc=@";
    cmd+=path+"' ";

    cmd+="-F id='"+usrId+"' ";
    cmd+="-F key='"+usrKey+"' ";

    if(fwToXcContest)cmd+="-F uploadXcontest='1' ";

    cmd+=url;
    qDebug()<<cmd;
    QString res = QString::fromStdString(exec(qPrintable(cmd)));
    qDebug()<<"res="<<res;
    bool ok;
    int resultCode = res.toInt(&ok);
    if(!ok)resultCode = -1;
    return resultCode;
}
