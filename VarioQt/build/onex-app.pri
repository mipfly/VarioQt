# Primary embedded application. No Desktop project or optional host module is included.
contains(CONFIG, "^(desktop|desktop_igc|simulator|docshooter|testcase|testlib|testing|sanitizer)$"): error("OneX forbids Desktop, Simulator, DocShooter and testing CONFIG options")
contains(DEFINES, "^(VARIOQT_DESKTOP.*|VARIOQT_DOCSHOOTER|NAVI_TESTING|VARIOQT_TESTING|VARIOQT_INPUT_TRACE|LOCAL_REPLAY)(=.*)?$"): error("OneX forbids Desktop, Simulator, DocShooter and testing defines")
contains(QT, testlib): error("OneX does not link QtTest")
VARIOQT_FLAG_VARIABLES = QMAKE_CFLAGS QMAKE_CFLAGS_RELEASE QMAKE_CFLAGS_DEBUG QMAKE_CXXFLAGS QMAKE_CXXFLAGS_RELEASE QMAKE_CXXFLAGS_DEBUG QMAKE_LFLAGS
for(flag, VARIOQT_FLAG_VARIABLES) {
    contains($$flag, "(-D|/D)(VARIOQT_DESKTOP.*|VARIOQT_DOCSHOOTER|NAVI_TESTING|VARIOQT_TESTING|VARIOQT_INPUT_TRACE|LOCAL_REPLAY).*|.*-fsanitize.*"): error("OneX forbids host/testing compiler and linker options")
}

include($$PWD/common.pri)
SOURCES += $$VARIOQT_SOURCE_ROOT/Platforms/OneX/OneXReplayServicePolicy.cpp
SOURCES += $$VARIOQT_SOURCE_ROOT/Platforms/OneX/OneXPlaybackPolicy.cpp
SOURCES += $$VARIOQT_SOURCE_ROOT/Platforms/OneX/OneXServices.cpp
TEMPLATE = app
TARGET = VarioQt
SOURCES += $$VARIOQT_SOURCE_ROOT/Threads/Fb2SPIThread.cpp \
           $$VARIOQT_SOURCE_ROOT/Platforms/OneX/OneXBootstrap.cpp

# Preserve legacy metadata for the plain entry point only; Release is not a test build.
!equals(VARIOQT_ARM_RELEASE, true): CONFIG += sanitizer

equals(VARIOQT_ARM_RELEASE, true) {
    !equals(QT_ARCH, arm): error("OneX Release requires the ARM Qt SDK")
    HEADERS += $$VARIOQT_SOURCE_ROOT/build/onex-release-guard.h
    QMAKE_CFLAGS += -include $$shell_quote($$VARIOQT_SOURCE_ROOT/build/onex-release-guard.h)
    QMAKE_CXXFLAGS += -include $$shell_quote($$VARIOQT_SOURCE_ROOT/build/onex-release-guard.h)
}

# Also inspect caller-supplied inputs; shared IGC/FlightAnalytics remain legitimate.
VARIOQT_INPUT_VARIABLES = SOURCES HEADERS FORMS RESOURCES
for(input, VARIOQT_INPUT_VARIABLES) {
    for(path, $$input) {
        contains(path, ".*(Desktop/|UnitTests/|Doc/DocShooter).*"): error("OneX input list contains host/test code")
    }
}
