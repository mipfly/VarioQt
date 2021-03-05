#include "mainui.h"
#include <QApplication>

#include "Threads/Fb2SPIThread.h"
#include "DataSources/LocalServer.h"
#include "Application/ApplicationManager.h"
#include "Connectivity/NetStatsManager.h"
#include "Sound/SoundManager.h"
#include "NavigationWaypoint/TaskManager.h"

#include "Hardware/FanetPlusInterface.h"

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    ApplicationManager::init();

#ifdef __ARMEL__
    Fb2SPIThread fbThread;
    fbThread.start();
#endif
    SoundManager::instance().playFile("bell.wav");
    NetStatsManager::instance();
    TaskManager::instance();

    FanetPlusInterface fni;

    mainui w;
    a.installEventFilter(&w);
    a.installTranslator(&ApplicationManager::instance().translator);
    w.show();
    w.activateWindow();

    a.exec();
#ifdef __ARMEL__
    fbThread.stop();
    fbThread.wait();
    qDebug()<<"fbThread thread closed";
#endif
    return 0;
}
