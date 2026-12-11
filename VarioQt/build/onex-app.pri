# Primary embedded application. No Desktop project or optional host module is included.
contains(CONFIG, "^(desktop|desktop_igc|simulator|docshooter|testcase|testlib|testing|sanitizer)$"): error("OneX forbids Desktop, Simulator, DocShooter and testing CONFIG options")
contains(DEFINES, "^(VARIOQT_DESKTOP.*|VARIOQT_DOCSHOOTER|NAVI_TESTING|VARIOQT_TESTING|VARIOQT_INPUT_TRACE|LOCAL_REPLAY)(=.*)?$"): error("OneX forbids Desktop, Simulator, DocShooter and testing defines")
contains(QT, testlib): error("OneX does not link QtTest")
VARIOQT_FLAG_VARIABLES = QMAKE_CFLAGS QMAKE_CFLAGS_RELEASE QMAKE_CFLAGS_DEBUG QMAKE_CXXFLAGS QMAKE_CXXFLAGS_RELEASE QMAKE_CXXFLAGS_DEBUG QMAKE_LFLAGS
for(flag, VARIOQT_FLAG_VARIABLES) {
    contains($$flag, "(-D|/D)(VARIOQT_DESKTOP.*|VARIOQT_DOCSHOOTER|NAVI_TESTING|VARIOQT_TESTING|VARIOQT_INPUT_TRACE|LOCAL_REPLAY).*|.*-fsanitize.*"): error("OneX forbids host/testing compiler and linker options")
}

include($$PWD/common.pri)
SOURCES += $$VARIOQT_SOURCE_ROOT/Platforms/OneX/OneXSimulationPolicy.cpp
SOURCES += $$VARIOQT_SOURCE_ROOT/Platforms/OneX/OneXPlaybackPolicy.cpp
SOURCES += $$VARIOQT_SOURCE_ROOT/Platforms/OneX/OneXServices.cpp
TEMPLATE = app
TARGET = VarioQt
SOURCES += $$VARIOQT_SOURCE_ROOT/Threads/Fb2SPIThread.cpp \
           $$VARIOQT_SOURCE_ROOT/Platforms/OneX/OneXBootstrap.cpp \
           $$VARIOQT_SOURCE_ROOT/Platforms/OneX/OneXLaunchProvenance.cpp \
           $$VARIOQT_SOURCE_ROOT/Platforms/OneX/OneXHardwareConfig.cpp
HEADERS += $$VARIOQT_SOURCE_ROOT/Platforms/OneX/OneXLaunchProvenance.h \
           $$VARIOQT_SOURCE_ROOT/Platforms/OneX/OneXHardwareConfig.h

# Preserve legacy metadata for the plain entry point only; Release is not a test build.
!equals(VARIOQT_ARM_RELEASE, true): CONFIG += sanitizer

equals(VARIOQT_ARM_RELEASE, true) {
    !equals(QT_ARCH, arm): error("OneX Release requires the ARM Qt SDK")
    HEADERS += $$VARIOQT_SOURCE_ROOT/build/onex-release-guard.h
    QMAKE_CFLAGS += -include $$shell_quote($$VARIOQT_SOURCE_ROOT/build/onex-release-guard.h)
    QMAKE_CXXFLAGS += -include $$shell_quote($$VARIOQT_SOURCE_ROOT/build/onex-release-guard.h)
}

# Input guard (host/test code and active DEMO/Replay components). Evaluated here and
# again at the end of each OneX project file, so late additions cannot bypass it.
include($$PWD/onex-input-guard.pri)
