#include "BtServerManager.h"

BtServerManager::BtServerManager()
{
    btServer = BTServer::fab();
    if(btServer != nullptr)
        btServer->startServer();
}
