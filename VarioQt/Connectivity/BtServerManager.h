#ifndef BTSERVERMANAGER_H
#define BTSERVERMANAGER_H

#include "BtServer.h"
#include "Ble/BleGattServer.h"

static const QtMessageHandler QT_DEFAULT_MESSAGE_HANDLER = qInstallMessageHandler(0);

class BtServerManager
{
    explicit BtServerManager();
    virtual ~BtServerManager();
public:
    static BtServerManager & instance()
    {
        static BtServerManager instance;
        return instance;
    }
    BTServer *btServer;
    BleGattServer *bleServer = nullptr;

private:
    static void myMessageHandler(QtMsgType type, const QMessageLogContext &context, const QString &msg);
};
#endif // BTSERVERMANAGER_H
