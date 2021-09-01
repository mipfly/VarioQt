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
#include "DataSources/LocalReplay.h"

class MyApp : public QApplication
{
    QElapsedTimer t;
public:
    MyApp(int &argc, char *argv[])
        : QApplication(argc,argv){}

    virtual ~MyApp() {};

    virtual bool notify(QObject* receiver, QEvent* event) Q_DECL_OVERRIDE
    {
        t.start();
        bool ret = QApplication::notify(receiver, event);
        if(t.elapsed() > 100)
            qDebug()<<"====notify:"<<event->type()<<" "<<receiver->objectName()<<" "<<t.elapsed()<<" ms";
        return ret;
    }

    /*
    bool event(QEvent *event) Q_DECL_OVERRIDE
    {
        QElapsedTimer timer;
        timer.start();
        bool r = QApplication::event(event);
        qint64 ms = timer.elapsed();
        if(ms>-1)
        {
            qDebug()<<"App event"<<event->type()<<" "<<ms;
        }
        return r;
    }
    */
};

int main(int argc, char *argv[])
{
    MyApp a(argc, argv);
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

    //LocalReplay lr("Brazil.log");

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
