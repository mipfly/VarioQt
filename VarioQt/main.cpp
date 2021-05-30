#include "mainui.h"
#include <QApplication>
#include "Application/VarioQSettings.h"

#include "Threads/Fb2SPIThread.h"
#include "DataSources/LocalServer.h"
#include "Application/ApplicationManager.h"
#include "Connectivity/NetStatsManager.h"
#include "Connectivity/ConnectivityManager.h"
#include "Sound/SoundManager.h"
#include "NavigationWaypoint/TaskManager.h"
#include "Avionics/FlightLogManager.h"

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
    ConnectivityManager::instance();
    FlightLogManager::instance();

    mainui w;
    a.installEventFilter(&w);
    a.installTranslator(&ApplicationManager::instance().translator);
    w.show();
    w.activateWindow();

    int returnCode = a.exec();
#ifdef __ARMEL__
    fbThread.stop();
    fbThread.wait();
    qDebug()<<"fbThread thread closed";
#endif
    return returnCode;
}
