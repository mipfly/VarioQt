#include "mainui.h"
#include <QApplication>
#include <QSslSocket>
#include <QImageReader>
#include "Application/VarioQSettings.h"

#include "Threads/Fb2SPIThread.h"
#include "DataSources/LocalServer.h"
#include "Application/ApplicationManager.h"
#include "Utils/CrashReporter.h"
#include "Application/Version.h"
#include "Connectivity/NetStatsManager.h"
#include "Connectivity/ConnectivityManager.h"
#include "Avionics/ThermalMap.h"
#include "Sound/SoundManager.h"
#include "Sound/SoundManagerFiles.h"
#include "NavigationWaypoint/TaskManager.h"
#include "Avionics/FlightLogManager.h"
#include "DataSources/LocalReplay.h"
#include "Hardware/HardwareManager.h"
#ifdef VARIOQT_DOCSHOOTER
#include "Doc/DocShooter.h"
#endif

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

//#define LOCAL_REPLAY

int main(int argc, char *argv[])
{
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    MyApp a(argc, argv);

    qDebug() << "SSL supported:" << QSslSocket::supportsSsl();
    qDebug() << "SSL library:" << QSslSocket::sslLibraryVersionString();
    qDebug() << "Image formats:" << QImageReader::supportedImageFormats();

    // Install before anything else can fault: reports land next to the flight
    // data (the rootfs has ~28 MB free, the data partition has gigabytes).
    CrashReporter::install("crash", Version::VarioQTVersion());

    ApplicationManager::init();

    // Before anything reads a mixer: an instrument with no mixer file has no
    // vario tone at all, and mixers otherwise only arrive per account.
    SoundManagerFiles::deployStandardMixers();

    SoundManager::instance().playFile("bell.wav");
    NetStatsManager::instance();
    TaskManager::instance();
    ConnectivityManager::instance();
    FlightLogManager::instance();
    ThermalMap::instance();   // start accumulating the thermal memory at boot

#ifdef LOCAL_REPLAY
    LocalReplay lr("localraw.log");
    lr.start();
#endif

#ifdef VARIOQT_DOCSHOOTER
    /* Layout and orientation are read as the UI is assembled, so a capture
       script has to have its say before the window exists. */
    DocShooter::preconfigure(a.arguments());
#endif

    mainui w;
    a.installEventFilter(&w);
    a.installTranslator(&ApplicationManager::instance().translator);
    w.show();
    w.activateWindow();

#ifdef VARIOQT_DOCSHOOTER
    /* Play a capture script for the pilot's manual and exit. Does nothing
       unless --shots is on the command line. */
    if (DocShooter::requested(a.arguments()))
        DocShooter::start(a.arguments());
    else if (DocShooter::simRequested(a.arguments()))
        DocShooter::startSim(a.arguments());
#endif

    int returnCode = a.exec();

#ifdef __ARMEL__
    HardwareManager::instance().fbThread.stop();
    HardwareManager::instance().fbThread.wait();
#endif
#ifdef LOCAL_REPLAY
    lr.stop();
#endif
    return returnCode;
}
