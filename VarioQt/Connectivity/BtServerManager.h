#ifndef BTSERVERMANAGER_H
#define BTSERVERMANAGER_H

#include "BtServer.h"

class BtServerManager
{
    explicit BtServerManager();
    virtual ~BtServerManager(){}
public:
    static BtServerManager & instance()
    {
        static BtServerManager instance;
        return instance;
    }
    BTServer *btServer;

private:
    static void myMessageHandler(QtMsgType type, const QMessageLogContext &, const QString &msg);
};
#endif // BTSERVERMANAGER_H
