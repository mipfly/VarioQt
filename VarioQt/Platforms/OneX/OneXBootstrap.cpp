#include "Application/PlatformBootstrap.h"
#include "OneXLaunchProvenance.h"
#if defined(VARIOQT_DESKTOP) || defined(VARIOQT_DESKTOP_IGC) || defined(VARIOQT_DESKTOP_SIMULATOR)
#error OneX bootstrap cannot be compiled in a Desktop target
#endif
#include "Application/ApplicationManager.h"
#include <QApplication>
#include <cstdlib>
#ifdef __ARMEL__
#include "Hardware/HardwareManager.h"
#include "OneXHardwareConfig.h"
#endif

struct PlatformBootstrap::State {};
PlatformBootstrap::PlatformBootstrap() = default;
PlatformBootstrap::~PlatformBootstrap() = default;

bool PlatformBootstrap::validateRuntime()
{
#ifdef __ARMEL__
    /* First, before QApplication and any LCD component: an invalid
       /etc/onex/hardware.conf ends the process here with
       OneX::HardwareConfigExitCode, so the SPI device, the GPIO lines and the
       panel are never touched. */
    OneX::requireHardwareConfig();
#endif
    return true;
}
bool PlatformBootstrap::configure(const QStringList &)
{
    OneX::launchProvenance();
    return true;
}

void PlatformBootstrap::initializeApplication()
{
#ifdef __ARMEL__
    //system("rm -r /var/log/*");

    /* Directories the app writes into but never creates itself. If one is
       missing the matching feature silently fails — most visibly, flight
       recording, which cannot open flights/. The init script does not make
       these, and neither does the logger, so ensure them here. mkdir -p is
       idempotent, so the ones already present cost nothing. */
    system("mkdir -p /mnt/mipfly/flights /mnt/mipfly/waypointFiles "
           "/mnt/mipfly/taskFiles /mnt/mipfly/hgt /mnt/mipfly/temp/update "
           "/mnt/mipfly/temp/bluetooth");

    /* Keep the data partition reachable from Windows. It is NTFS, and ntfs3 maps
       the Unix "other" bits onto the Windows "Everyone" ACE, so files made
       without them (the default umask writes 0600, core dumps are always 0600)
       show up locked over USB mass storage. The mass-storage path fixes this
       just before handing the disk over (see PowerOffManager), but doing it at
       startup too means files created during a session are already accessible if
       the card is read some other way. Backgrounded so it never delays boot;
       it only touches metadata, so it is quick even with the large map files.
       Runs after the mkdir above so the new directories are covered too. */
    system("chmod -R a+rwX /mnt/mipfly &");
#endif
    ApplicationManager::init();
}

void PlatformBootstrap::initializeSettings() {}
bool PlatformBootstrap::liveXcEnabled() const { return true; }
void PlatformBootstrap::prepareWindow(const QStringList &) {}
void PlatformBootstrap::configureWindow(mainui &) {}

int PlatformBootstrap::exec(QApplication &application, mainui &)
{
    const int returnCode = application.exec();
#ifdef __ARMEL__
    HardwareManager::instance().fbThread.stop();
    HardwareManager::instance().fbThread.wait();
#endif
    return returnCode;
}
