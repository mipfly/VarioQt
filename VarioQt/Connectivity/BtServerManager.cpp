#include "BtServerManager.h"

BtServerManager::BtServerManager()
{
    btServer = BTServer::fab();
    if(btServer != nullptr)
        btServer->startServer();

    qInstallMessageHandler(myMessageHandler);
}

void BtServerManager::myMessageHandler(QtMsgType type, const QMessageLogContext &, const QString & msg)
{
    QString txt;
    switch (type) {
    case QtDebugMsg:
        txt = QString("Debug: %1").arg(msg);
        break;
    case QtWarningMsg:
        txt = QString("Warning: %1").arg(msg);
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
