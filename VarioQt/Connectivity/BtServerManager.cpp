#include "BtServerManager.h"
#include <QThread>

BtServerManager::BtServerManager()
{
    btServer = BTServer::fab();
    if(btServer != nullptr)
    {
        btServer->startServer();
        if(btServer->getGpsPostscale()==0 && btServer->getVarioPostscale()==0)
            qInstallMessageHandler(myMessageHandler);
    }
    else
    {
#ifdef __ARMEL__
        QThread::sleep(5);
        btServer = BTServer::fab();
        if(btServer != nullptr)
        {
            btServer->startServer();
            if(btServer->getGpsPostscale()==0 && btServer->getVarioPostscale()==0)
                qInstallMessageHandler(myMessageHandler);
        }
#endif
    }
}

BtServerManager::~BtServerManager()
{
    if(btServer!=nullptr)
        delete btServer;
}

void BtServerManager::myMessageHandler(QtMsgType type, const QMessageLogContext &context, const QString & msg)
{
    (*QT_DEFAULT_MESSAGE_HANDLER)(type, context, msg);
    QString txt;
    switch (type) {
    case QtDebugMsg:
        txt = QString("Debug: %1").arg(msg);
        break;
    case QtWarningMsg:
        txt = QString("War`ning: %1").arg(msg);
        break;
    case QtCriticalMsg:
        txt = QString("Critical: %1").arg(msg);
        break;
    case QtFatalMsg:
        txt = QString("Fatal: %1").arg(msg);
        break;
    default:
        break;
    }

    if(BtServerManager::instance().btServer != nullptr)
        BtServerManager::instance().btServer->sendDebugMessage(txt);
}
