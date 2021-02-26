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
};
#endif // BTSERVERMANAGER_H
