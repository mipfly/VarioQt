#include "mainui.h"
#include <QApplication>

#include "Threads/Fb2SPIThread.h"
#include "DataSources/LocalServer.h"
#include "Application/ApplicationManager.h"

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    ApplicationManager::init();

#ifdef __ARMEL__
    Fb2SPIThread fbThread;
    fbThread.start();
#endif
    mainui w;
    a.installEventFilter(&w);
    w.show();
    w.activateWindow();
    a.exec();
    return 0;
}
