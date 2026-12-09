VARIOQT_ARM_RELEASE = true
include($$PWD/build/onex-app.pri)

DEFINES -= FAKE_SOUND
DEFINES -= FAKE_GPS
DEFINES -= FAKE_CONDOR
DEFINES += USE_SERIAL USE_GPS USE_SOUND
DEFINES += USE_MIPFLY_LOGGER
#DEFINES += GPS_PASS_ALL

QMAKE_CXXFLAGS_RELEASE -= -O2 -O0
QMAKE_CXXFLAGS_RELEASE += -O3
QMAKE_CXXFLAGS += -mfpu=neon -mfloat-abi=hard

CONFIG += release
CONFIG += force_debug_info
CONFIG += separate_debug_info
LIBS += -lgpiod
#CONFIG+=debug
# Re-check inputs added after the common include (LIVE-only guard).
include($$PWD/build/onex-input-guard.pri)
