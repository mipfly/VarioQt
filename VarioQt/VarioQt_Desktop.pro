# Native desktop foundation. Keep the shared application manifest authoritative.
include($$PWD/VarioQt.pro)

!equals(QT_ARCH, x86_64): error("VarioQtDesktop requires native x86-64 Qt")
contains(DEFINES, LOCAL_REPLAY): error("LOCAL_REPLAY is not a desktop foundation feature")

DEFINES += VARIOQT_DESKTOP
TARGET = VarioQtDesktop

# Physical ST7306 transfer is not a desktop rendering backend.
SOURCES -= Threads/Fb2SPIThread.cpp
