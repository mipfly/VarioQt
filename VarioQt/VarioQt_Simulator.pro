# Explicit native-only variant; production and ordinary desktop manifests never
# include the simulator bridge. Keep the ordinary persistent binary untouched.
include($$PWD/VarioQt_Desktop.pro)
contains(DEFINES, __ARMEL__): error("Simulator bridge is forbidden on ARM")
!equals(QT_ARCH, x86_64): error("Simulator bridge requires native x86-64 Qt")
contains(CONFIG, docshooter): error("Simulator must not enable DocShooter")
DEFINES += VARIOQT_DESKTOP_SIMULATOR
SOURCES += Desktop/SimulatorInputBridge.cpp Desktop/SimulatorFlightInput.cpp Desktop/SimulatorFlightTrace.cpp
HEADERS += Desktop/SimulatorInputBridge.h Desktop/SimulatorFlightInput.h
LIBS += -lX11
