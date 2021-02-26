#include "BtServerManager.h"

BtServerManager::BtServerManager()
{
    btServer = BTServer::BTServerFab();
    if(btServer != nullptr)
        btServer->startServer();
}
