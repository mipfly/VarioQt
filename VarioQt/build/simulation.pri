# Active simulation components: DEMO presentation/playback, Replay playback and
# the developer raw-log feeders. Included by the Desktop target only; the OneX
# targets (VarioQt.pro, VarioQt_Release.pro) must never list these inputs, and
# build/onex-app.pri rejects them. Passive shared types stay in common.pri:
# Demo/DemoFlightHistory, Demo/DemoAudioState.h, the IGC reader and samples.
SOURCES += \
    $$VARIOQT_SOURCE_ROOT/Demo/RawDemoPlayer.cpp \
    $$VARIOQT_SOURCE_ROOT/Demo/RawDemoRecord.cpp \
    $$VARIOQT_SOURCE_ROOT/Demo/RawDemoDecoder.cpp \
    $$VARIOQT_SOURCE_ROOT/Demo/DemoPresentation.cpp \
    $$VARIOQT_SOURCE_ROOT/Demo/DemoService.cpp \
    $$VARIOQT_SOURCE_ROOT/Demo/DemoUiController.cpp \
    $$VARIOQT_SOURCE_ROOT/Demo/DemoIndicator.cpp \
    $$VARIOQT_SOURCE_ROOT/Replay/IgcFrameAdapter.cpp \
    $$VARIOQT_SOURCE_ROOT/Replay/ReplayEligibility.cpp \
    $$VARIOQT_SOURCE_ROOT/Replay/ReplayClock.cpp \
    $$VARIOQT_SOURCE_ROOT/Replay/PlaybackScheduler.cpp \
    $$VARIOQT_SOURCE_ROOT/Application/ReplayService.cpp \
    $$VARIOQT_SOURCE_ROOT/DataSources/LocalReplay.cpp \
    $$VARIOQT_SOURCE_ROOT/DataSources/RawWebReplay.cpp \
    $$VARIOQT_SOURCE_ROOT/Sound/DemoAudioAdapter.cpp \
    $$VARIOQT_SOURCE_ROOT/Desktop/DesktopSimulationEntry.cpp \
    $$VARIOQT_SOURCE_ROOT/Desktop/DesktopSimulationMenu.cpp \
    $$VARIOQT_SOURCE_ROOT/Desktop/DesktopSimulationHistory.cpp \
    $$VARIOQT_SOURCE_ROOT/Desktop/DesktopSimulationPolicy.cpp
HEADERS += \
    $$VARIOQT_SOURCE_ROOT/Demo/RawDemoPlayer.h \
    $$VARIOQT_SOURCE_ROOT/Demo/RawDemoRecord.h \
    $$VARIOQT_SOURCE_ROOT/Demo/RawDemoDecoder.h \
    $$VARIOQT_SOURCE_ROOT/Demo/DemoPresentation.h \
    $$VARIOQT_SOURCE_ROOT/Demo/DemoService.h \
    $$VARIOQT_SOURCE_ROOT/Demo/DemoUiController.h \
    $$VARIOQT_SOURCE_ROOT/Demo/DemoUiHost.h \
    $$VARIOQT_SOURCE_ROOT/Demo/DemoIndicator.h \
    $$VARIOQT_SOURCE_ROOT/Replay/IgcFrameAdapter.h \
    $$VARIOQT_SOURCE_ROOT/Replay/ReplayEligibility.h \
    $$VARIOQT_SOURCE_ROOT/Replay/ReplayClock.h \
    $$VARIOQT_SOURCE_ROOT/Replay/PlaybackScheduler.h \
    $$VARIOQT_SOURCE_ROOT/Application/ReplayService.h \
    $$VARIOQT_SOURCE_ROOT/DataSources/LocalReplay.h \
    $$VARIOQT_SOURCE_ROOT/DataSources/RawWebReplay.h \
    $$VARIOQT_SOURCE_ROOT/Sound/DemoAudioAdapter.h
