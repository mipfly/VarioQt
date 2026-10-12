#include "BtServerManager.h"
#include <QThread>

BtServerManager::BtServerManager()
{
#ifdef VARIOQT_DESKTOP
    btServer = nullptr;
#else
    btServer = BTServer::fab();
    if(btServer != nullptr)
    {
        btServer->startServer();
        if(btServer->getGpsHz()==0 && btServer->getVarioHz()==0)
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
            if(btServer->getGpsHz()==0 && btServer->getVarioHz()==0)
                qInstallMessageHandler(myMessageHandler);
        }
#endif
    }

    // Mirror telemetry over BLE so iOS clients (which cannot use classic
    // RFCOMM/SPP) can receive it too.
    if(btServer != nullptr)
    {
        bleServer = BleGattServer::fab();
        if(bleServer != nullptr)
        {
            bleServer->start();
            btServer->setBleServer(bleServer);
        }
    }
#endif
}

BtServerManager::~BtServerManager()
{
    if(btServer!=nullptr)
        delete btServer;
    if(bleServer!=nullptr)
        delete bleServer;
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
