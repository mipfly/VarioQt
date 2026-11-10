# Optional native bridge target. IGC is separate: pass CONFIG+=desktop_igc explicitly.
contains(CONFIG, docshooter): error("Simulator must not enable DocShooter")
include($$PWD/desktop-app.pri)
DEFINES += VARIOQT_DESKTOP_SIMULATOR
SOURCES += $$VARIOQT_SOURCE_ROOT/Desktop/SimulatorInputBridge.cpp \
           $$VARIOQT_SOURCE_ROOT/Desktop/SimulatorFlightInput.cpp \
           $$VARIOQT_SOURCE_ROOT/Desktop/SimulatorFlightTrace.cpp
HEADERS += $$VARIOQT_SOURCE_ROOT/Desktop/SimulatorInputBridge.h \
           $$VARIOQT_SOURCE_ROOT/Desktop/SimulatorFlightInput.h
LIBS += -lX11
