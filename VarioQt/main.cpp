#include "Avionics/FlightDataSession.h"
#include "mainui.h"
#include <QApplication>
#include <QSslSocket>
#include <QImageReader>
#include <QDir>
#ifdef VARIOQT_DESKTOP
#include <QFileInfo>
#include <cstdio>
#include "GlobalDefines.h"
#endif
#include "Application/VarioQSettings.h"
#include "Application/TakeoffLocationService.h"

#include "Threads/Fb2SPIThread.h"
#include "DataSources/LocalServer.h"
#include "Application/ApplicationManager.h"
#include "Utils/CrashReporter.h"
#include "Application/Version.h"
#include "Connectivity/NetStatsManager.h"
#include "Connectivity/ConnectivityManager.h"
#include "Avionics/ThermalMap.h"
#include "Avionics/GroundSpeedAverage.h"
#include "Avionics/LiveXcSession.h"
#include "Avionics/AircraftManager.h"
#include "Sound/SoundManager.h"
#include "Sound/SoundManagerFiles.h"
#include "NavigationWaypoint/TaskManager.h"
#include "Avionics/FlightLogManager.h"
#include "DataSources/LocalReplay.h"
#include "Hardware/HardwareManager.h"
#ifdef VARIOQT_DESKTOP_SIMULATOR
#include "Desktop/SimulatorInputBridge.h"
#endif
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
#ifdef VARIOQT_DESKTOP
    // Refuse accidental execution in the source/data tree or with host settings.
    // Desktop/run.sh prepares this private working directory without global edits.
    const QString runtime = QString::fromLocal8Bit(qgetenv("VARIOQT_DESKTOP_RUNTIME"));
    if (runtime.isEmpty() || QDir::currentPath() != runtime ||
        QString::fromLocal8Bit(qgetenv("XDG_CONFIG_HOME")) != runtime + "/config" ||
        QString::fromLocal8Bit(qgetenv("HOME")) != runtime + "/home" ||
        !QFileInfo(runtime + "/.varioqt-desktop-runtime").isFile()) {
        std::fprintf(stderr, "VarioQtDesktop requires the private runtime prepared by Desktop/run.sh\n");
        return 1;
    }
#endif
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    MyApp a(argc, argv);

    qDebug() << "SSL supported:" << QSslSocket::supportsSsl();
    qDebug() << "SSL library:" << QSslSocket::sslLibraryVersionString();
    qDebug() << "Image formats:" << QImageReader::supportedImageFormats();

    // Install before anything else can fault: reports land next to the flight
    // data (the rootfs has ~28 MB free, the data partition has gigabytes).
    CrashReporter::install("crash", Version::VarioQTVersion());

    FlightDataSession::instance(); // process-lifetime LIVE isolation policy
    ApplicationManager::init();
    {
        // Freeze the external catalogue before any takeoff can be detected.
        VarioQSettings settings;
        auto &takeoffs = TakeoffLocationService::instance();
        takeoffs.initializeOnce(
            QDir(WaypointManager::getWaypoitPath()).filePath(TakeoffCatalogue::fileName()),
            settings.value(TakeoffIdentification::radiusSettingsKey()));
        const auto &catalogue = takeoffs.catalogue();
        const auto status = catalogue.status();
        auto diagnostic = status == TakeoffCatalogue::Status::Invalid
                || status == TakeoffCatalogue::Status::Unreadable
                || status == TakeoffCatalogue::Status::Uninitialized ? qWarning() : qInfo();
        diagnostic << "Takeoff catalogue" << int(status)
                << "issue" << int(catalogue.diagnostic().issue)
                << "line" << catalogue.diagnostic().line
                << "records" << catalogue.diagnostic().records
                << "radius" << takeoffs.radiusConfiguration().meters
                << "default" << takeoffs.radiusConfiguration().usedDefault;
    }
#ifdef VARIOQT_DESKTOP
    VarioQSettings desktopSettings;
    if (!desktopSettings.contains("Ui/uiFileName"))
        desktopSettings.setValue("Ui/uiFileName", "HDefault.xml");
#endif

    // Before anything reads a mixer: an instrument with no mixer file has no
    // vario tone at all, and mixers otherwise only arrive per account.
    SoundManagerFiles::deployStandardMixers();

    SoundManager::instance().playFile("bell.wav");
    NetStatsManager::instance();
    TaskManager::instance();
    ConnectivityManager::instance();
    FlightLogManager::instance();
    ThermalMap::instance();   // start accumulating the thermal memory at boot
    GroundSpeedAverage::instance(); // shared GPS speed history survives page changes
    auto *liveXc = new LiveXcSession(&a);
    liveXc->setObjectName("live-xc-session");
    if (!liveXc->initialize(FlightDataRouter::instance(), AircraftManager::instance().takeoffDetect))
        qWarning("LIVE XC lifecycle initialization failed; service remains disabled");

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
#ifdef VARIOQT_DESKTOP_SIMULATOR
    if (!qgetenv("VARIOQT_SIM_SOCKET").isEmpty())
        w.setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::X11BypassWindowManagerHint);
#endif
#ifdef VARIOQT_DESKTOP
    const bool landscape = ApplicationManager::instance().landscapeMode();
    w.resize(landscape ? LCD_HEIGHT : LCD_WIDTH, landscape ? LCD_WIDTH : LCD_HEIGHT);
#endif
    a.installEventFilter(&w);
    a.installTranslator(&ApplicationManager::instance().translator);
    w.show();
    w.activateWindow();

#ifdef VARIOQT_DESKTOP_SIMULATOR
    // Ordinary launches have no endpoint and therefore no bridge or GPIO timers.
    SimulatorInputBridge simulatorBridge(&w);
    if (!simulatorBridge.startFromEnvironment()) return 2;
#endif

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
