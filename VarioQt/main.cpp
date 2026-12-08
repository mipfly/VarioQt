#include "Application/PlatformBootstrap.h"
#include "Avionics/FlightDataSession.h"
#include "mainui.h"
#include <QApplication>
#include <QTimer>
#include <QSslSocket>
#include <QImageReader>
#include <QDir>
#include "Application/VarioQSettings.h"
#include "Application/TakeoffLocationService.h"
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
    if (!PlatformBootstrap::validateRuntime()) return 1;
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    MyApp a(argc, argv);

    qDebug() << "SSL supported:" << QSslSocket::supportsSsl();
    qDebug() << "SSL library:" << QSslSocket::sslLibraryVersionString();
    qDebug() << "Image formats:" << QImageReader::supportedImageFormats();

    // Install before anything else can fault: reports land next to the flight
    // data (the rootfs has ~28 MB free, the data partition has gigabytes).
    CrashReporter::install("crash", Version::VarioQTVersion());

    PlatformBootstrap platform;
    if (!platform.configure(a.arguments())) return 2;
    FlightDataSession::instance(); // process-lifetime LIVE isolation policy
    platform.initializeApplication();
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
    platform.initializeSettings();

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
    if (platform.liveXcEnabled()) {
        if (!liveXc->initialize(FlightDataRouter::instance(), AircraftManager::instance().takeoffDetect))
            qWarning("LIVE XC lifecycle initialization failed; service remains disabled");
    }

#ifdef LOCAL_REPLAY
    LocalReplay lr("localraw.log");
    lr.start();
#endif

    platform.prepareWindow(a.arguments());

    mainui w;
    platform.configureWindow(w);
    a.installEventFilter(&w);
    a.installTranslator(&ApplicationManager::instance().translator);
    w.show();
    w.activateWindow();

    // ApplicationReady: delivered by the running event loop, after every
    // service and the main window above have been constructed. Starts the WiFi
    // monitor; it does not switch the radio.
    QTimer::singleShot(0, &ConnectivityManager::instance(),
                       &ConnectivityManager::applicationReady);

    int returnCode = platform.exec(a, w);

#ifdef LOCAL_REPLAY
    lr.stop();
#endif
    return returnCode;
}
