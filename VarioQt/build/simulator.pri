# Optional native bridge target. IGC is separate: pass CONFIG+=desktop_igc explicitly.
contains(CONFIG, docshooter): error("Simulator must not enable DocShooter")
include($$PWD/desktop-app.pri)
DEFINES += VARIOQT_DESKTOP_SIMULATOR
# SimulatorFlightInput/SimulatorFlightTrace are shared Desktop sources owned by desktop-app.pri
# (LocalServer links simulatorFlightSocket in every Desktop target); only the X11 bridge is
# Simulator-specific. Listing them again produced duplicate objects and multiple definitions.
SOURCES += $$VARIOQT_SOURCE_ROOT/Desktop/SimulatorInputBridge.cpp
HEADERS += $$VARIOQT_SOURCE_ROOT/Desktop/SimulatorInputBridge.h
LIBS += -lX11
