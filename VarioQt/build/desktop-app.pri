# Native application; never inherit the embedded executable project.
!equals(QT_ARCH, x86_64): error("VarioQtDesktop requires native x86-64 Qt")
contains(DEFINES, "^(__ARMEL__|__arm__|__aarch64__)(=.*)?$"): error("Desktop cannot use ARM defines")
contains(DEFINES, LOCAL_REPLAY): error("LOCAL_REPLAY is not a Desktop foundation feature")
include($$PWD/common.pri)
include($$PWD/simulation.pri)
SOURCES += $$VARIOQT_SOURCE_ROOT/Desktop/DesktopReplayServicePolicy.cpp
SOURCES += $$VARIOQT_SOURCE_ROOT/Desktop/DesktopPlaybackPolicy.cpp
SOURCES += $$VARIOQT_SOURCE_ROOT/Desktop/DesktopServices.cpp
TEMPLATE = app
TARGET = VarioQtDesktop
DEFINES += VARIOQT_DESKTOP
SOURCES += $$VARIOQT_SOURCE_ROOT/Desktop/DesktopBootstrap.cpp \
           $$VARIOQT_SOURCE_ROOT/Desktop/DesktopRawFeed.cpp \
           $$VARIOQT_SOURCE_ROOT/Desktop/DesktopResourceDialog.cpp \
           $$VARIOQT_SOURCE_ROOT/Desktop/DesktopSession.cpp \
           $$VARIOQT_SOURCE_ROOT/Desktop/DesktopShellWindow.cpp \
           $$VARIOQT_SOURCE_ROOT/Desktop/DesktopSimClock.cpp \
           $$VARIOQT_SOURCE_ROOT/Desktop/DesktopSt7306Adapter.cpp \
           $$VARIOQT_SOURCE_ROOT/Desktop/SimulatorFlightInput.cpp \
           $$VARIOQT_SOURCE_ROOT/Desktop/SimulatorFlightTrace.cpp
HEADERS += $$VARIOQT_SOURCE_ROOT/Desktop/DesktopRawFeed.h \
           $$VARIOQT_SOURCE_ROOT/Desktop/DesktopResourceDialog.h \
           $$VARIOQT_SOURCE_ROOT/Desktop/DesktopSession.h \
           $$VARIOQT_SOURCE_ROOT/Desktop/DesktopShellWindow.h \
           $$VARIOQT_SOURCE_ROOT/Desktop/DesktopSimClock.h \
           $$VARIOQT_SOURCE_ROOT/Desktop/DesktopSt7306Adapter.h \
           $$VARIOQT_SOURCE_ROOT/Desktop/SimulatorFlightInput.h
RESOURCES += $$VARIOQT_SOURCE_ROOT/Desktop/desktop_assets.qrc
# Existing metadata only; no new sanitizer flags or runtime instrumentation.
CONFIG += sanitizer

contains(CONFIG, desktop_igc) {
    DEFINES += VARIOQT_DESKTOP_IGC
    SOURCES += $$VARIOQT_SOURCE_ROOT/Desktop/DesktopIgc.cpp
    HEADERS += $$VARIOQT_SOURCE_ROOT/Desktop/DesktopIgc.h
}
contains(DEFINES, "^VARIOQT_DESKTOP_IGC(=.*)?$"):!contains(CONFIG, desktop_igc): error("Select Desktop IGC with CONFIG+=desktop_igc")

contains(CONFIG, docshooter) {
    DEFINES += VARIOQT_DOCSHOOTER
    SOURCES += $$VARIOQT_SOURCE_ROOT/Doc/DocShooter.cpp
    HEADERS += $$VARIOQT_SOURCE_ROOT/Doc/DocShooter.h
}
