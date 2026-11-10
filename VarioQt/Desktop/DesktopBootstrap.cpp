#include "Application/PlatformBootstrap.h"
#if !defined(VARIOQT_DESKTOP) || defined(__arm__) || defined(__aarch64__)
#error Desktop bootstrap requires the native Desktop target
#endif
#include "Application/ApplicationManager.h"
#include "Application/VarioQSettings.h"
#include "GlobalDefines.h"
#include "mainui.h"
#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <cstdio>
#ifdef VARIOQT_DESKTOP_IGC
#include "Desktop/DesktopIgc.h"
#endif
#ifdef VARIOQT_DESKTOP_SIMULATOR
#include "Desktop/SimulatorInputBridge.h"
#endif
#ifdef VARIOQT_DOCSHOOTER
#include "Doc/DocShooter.h"
#endif

struct PlatformBootstrap::State {
    std::unique_ptr<VarioQSettings> settings;
};
PlatformBootstrap::PlatformBootstrap() : mState(new State) {}
PlatformBootstrap::~PlatformBootstrap() = default;

bool PlatformBootstrap::validateRuntime()
{
    // Refuse accidental execution in the source/data tree or with host settings.
    // Desktop/run.sh prepares this private working directory without global edits.
    const QString runtime = QString::fromLocal8Bit(qgetenv("VARIOQT_DESKTOP_RUNTIME"));
    if (runtime.isEmpty() || QDir::currentPath() != runtime ||
        QString::fromLocal8Bit(qgetenv("XDG_CONFIG_HOME")) != runtime + "/config" ||
        QString::fromLocal8Bit(qgetenv("HOME")) != runtime + "/home" ||
        !QFileInfo(runtime + "/.varioqt-desktop-runtime").isFile()) {
        std::fprintf(stderr, "VarioQtDesktop requires the private runtime prepared by Desktop/run.sh\n");
        return false;
    }
    return true;
}

bool PlatformBootstrap::configure(const QStringList &arguments)
{
#ifdef VARIOQT_DESKTOP_IGC
    return DesktopIgc::configure(arguments);
#else
    Q_UNUSED(arguments);
    return true;
#endif
}

void PlatformBootstrap::initializeApplication()
{
    ApplicationManager::init();
}

void PlatformBootstrap::initializeSettings()
{
    mState->settings.reset(new VarioQSettings);
    auto &desktopSettings = *mState->settings;
    if (!desktopSettings.contains("Ui/uiFileName"))
        desktopSettings.setValue("Ui/uiFileName", "HDefault.xml");
}

bool PlatformBootstrap::liveXcEnabled() const
{
#ifdef VARIOQT_DESKTOP_IGC
    return !DesktopIgc::requested();
#else
    return true;
#endif
}

void PlatformBootstrap::prepareWindow(const QStringList &arguments)
{
    Q_UNUSED(arguments);
#ifdef VARIOQT_DOCSHOOTER
    /* Layout and orientation are read as the UI is assembled, so a capture
       script has to have its say before the window exists. */
    DocShooter::preconfigure(arguments);
#endif

}

void PlatformBootstrap::configureWindow(mainui &w)
{
#ifdef VARIOQT_DESKTOP_SIMULATOR
    if (!qgetenv("VARIOQT_SIM_SOCKET").isEmpty())
        w.setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::X11BypassWindowManagerHint);
#endif
#ifdef VARIOQT_DESKTOP
    const bool landscape = ApplicationManager::instance().landscapeMode();
    w.resize(landscape ? LCD_HEIGHT : LCD_WIDTH, landscape ? LCD_WIDTH : LCD_HEIGHT);
#endif
}

int PlatformBootstrap::exec(QApplication &a, mainui &w)
{
    Q_UNUSED(w);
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

#ifdef VARIOQT_DESKTOP_IGC
    DesktopIgc *desktopIgc = DesktopIgc::requested() ? new DesktopIgc(w, &a) : nullptr;
#endif
    int returnCode = a.exec();
#ifdef VARIOQT_DESKTOP_IGC
    delete desktopIgc;
#endif

    return returnCode;
}
