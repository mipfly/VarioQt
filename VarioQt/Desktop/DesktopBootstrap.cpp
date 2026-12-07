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
#include <QProcess>
#include <QStandardPaths>
#include <cstdio>
#ifndef Q_OS_WIN
#include <unistd.h>
#endif
#include <vector>
#ifdef VARIOQT_DESKTOP_IGC
#include "Desktop/DesktopIgc.h"
#endif
#include "Desktop/DesktopRawFeed.h"
#include "Desktop/DesktopSession.h"
#if defined(VARIOQT_DESKTOP) && !defined(VARIOQT_DESKTOP_SIMULATOR)
#include "Desktop/DesktopShellWindow.h"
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
    // Desktop/run.sh (or AppImage AppRun / Windows portable wrapper) prepares this private working directory.
    const QString runtime = qEnvironmentVariable("VARIOQT_DESKTOP_RUNTIME");
    const bool appImageMode = (qgetenv("ONEX_SIM_APPIMAGE") == "1") && !qgetenv("APPDIR").isEmpty();
    const bool portableMode = (qgetenv("ONEX_SIM_PORTABLE") == "1");
    const QString canonRuntime = QDir(runtime).canonicalPath();
    const QString canonCwd = QDir::current().canonicalPath();
    if (runtime.isEmpty() || canonRuntime.isEmpty() || canonCwd != canonRuntime ||
        !QFileInfo(runtime + "/.varioqt-desktop-runtime").isFile()) {
        std::fprintf(stderr, "VarioQtDesktop requires the private runtime prepared by Desktop/run.sh, AppRun, or the portable launcher\n");
        return false;
    }
    if (appImageMode) {
        if (qEnvironmentVariable("XDG_CONFIG_HOME").isEmpty() ||
            qEnvironmentVariable("XDG_DATA_HOME").isEmpty()) {
            std::fprintf(stderr, "VarioQtDesktop AppImage mode requires XDG_CONFIG_HOME and XDG_DATA_HOME\n");
            return false;
        }
        return true;
    }
#ifdef Q_OS_WIN
    if (portableMode || !QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation).isEmpty()) {
        return true;
    }
    return false;
#else
    Q_UNUSED(portableMode);
    if (qEnvironmentVariable("XDG_CONFIG_HOME") != runtime + "/config" ||
        qEnvironmentVariable("HOME") != runtime + "/home") {
        std::fprintf(stderr, "VarioQtDesktop requires the private runtime prepared by Desktop/run.sh\n");
        return false;
    }
    return true;
#endif
}

bool PlatformBootstrap::configure(const QStringList &arguments)
{
    QStringList effArgs = arguments;
    const int sessIdx = effArgs.indexOf(QStringLiteral("--desktop-session"));
    if (sessIdx >= 0 && sessIdx + 1 < effArgs.size()) {
        const QString sessPath = effArgs.at(sessIdx + 1);
        DesktopSessionConfig cfg;
        QString err;
        if (!DesktopSession::loadFromFile(sessPath, cfg, err)) {
            qCritical("Desktop session load failed: %s", qPrintable(err));
            return false;
        }
        const auto rep = DesktopSession::validate(cfg);
        if (!rep.ok) {
            qCritical("Desktop session validation failed: %s", qPrintable(rep.errors.join(QStringLiteral("; "))));
            return false;
        }
        QCoreApplication::setOrganizationName(QStringLiteral("Techswarm"));
        QCoreApplication::setApplicationName(QStringLiteral("VarioQtDesktop"));
        bool needsRestart = false;
        if (!DesktopSession::applyToRuntime(cfg, cfg, needsRestart, err, false)) {
            qCritical("Desktop session apply failed: %s", qPrintable(err));
            return false;
        }
        effArgs = DesktopSession::buildCliArgsForSession(cfg);
    }
    if (!DesktopRawFeed::instance().configureFromArgs(effArgs)) return false;
#ifdef VARIOQT_DESKTOP_IGC
    if (DesktopRawFeed::instance().requested() && effArgs.contains(QStringLiteral("--desktop-igc")))
        return false;
    return DesktopIgc::configure(effArgs);
#else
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
    const bool useShell = !(DesktopIgc::requested() && DesktopIgc::isValidationMode())
                          && a.arguments().contains(QStringLiteral("--desktop-sim"));
    DesktopIgc *desktopIgc = (DesktopIgc::requested() && !useShell) ? new DesktopIgc(w, &a) : nullptr;
#else
    const bool useShell = a.arguments().contains(QStringLiteral("--desktop-sim"));
#endif
#if defined(VARIOQT_DESKTOP) && !defined(VARIOQT_DESKTOP_SIMULATOR) && !defined(VARIOQT_DOCSHOOTER)
    std::unique_ptr<DesktopShellWindow> shell;
    if (useShell) {
        shell.reset(new DesktopShellWindow(w, a.arguments()));
        shell->show();
    }
#endif
    int returnCode = a.exec();
#ifdef VARIOQT_DESKTOP_IGC
    delete desktopIgc;
#endif
#if defined(VARIOQT_DESKTOP) && !defined(VARIOQT_DESKTOP_SIMULATOR) && !defined(VARIOQT_DOCSHOOTER)
    shell.reset();
    if (DesktopShellWindow::restartRequested()) {
        const QStringList nextArgs = DesktopShellWindow::restartArgs();
        DesktopShellWindow::clearRestartRequested();
#ifdef Q_OS_WIN
        const QStringList launchArgs = !nextArgs.isEmpty() ? nextArgs : QStringList(a.arguments().mid(1));
        QProcess::startDetached(QCoreApplication::applicationFilePath(), launchArgs, QDir::currentPath());
        return returnCode;
#else
        const QByteArray exe = QCoreApplication::applicationFilePath().toLocal8Bit();
        QList<QByteArray> rawArgs;
        if (!nextArgs.isEmpty()) {
            rawArgs << exe;
            for (const QString &arg : nextArgs) rawArgs << arg.toLocal8Bit();
        } else {
            for (const QString &arg : a.arguments()) rawArgs << arg.toLocal8Bit();
        }
        std::vector<char *> argv;
        for (const QByteArray &ba : rawArgs) argv.push_back(const_cast<char *>(ba.constData()));
        argv.push_back(nullptr);
        execv(exe.constData(), argv.data());
#endif
    }
#endif

    return returnCode;
}
