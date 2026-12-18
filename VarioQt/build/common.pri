# Shared declarations only. Paths are anchored to the existing source tree.
VARIOQT_SOURCE_ROOT = $$clean_path($$PWD/..)

#-------------------------------------------------
#
# Project created by QtCreator 2020-11-10T13:29:52
#
#-------------------------------------------------
QT       += core gui bluetooth network serialport sql
unix: QT += dbus

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets


QMAKE_CXXFLAGS += -std=c++11
QMAKE_CXXFLAGS += -Wno-int-to-pointer-cast
QMAKE_CXXFLAGS += -Wno-unused-result
QMAKE_CXXFLAGS += -Wno-deprecated-declarations
QMAKE_CXXFLAGS += -Wno-deprecated-copy
QMAKE_CXXFLAGS += -Wno-expansion-to-defined

INCLUDEPATH += $$[QT_SYSROOT]/usr/include/eigen3
win32: INCLUDEPATH += /usr/include/eigen3

#CONFIG += object_parallel_to_source


# The following define makes your compiler emit warnings if you use
# any feature of Qt which has been marked as deprecated (the exact warnings
# depend on your compiler). Please consult the documentation of the
# deprecated API in order to know how to port your code away from it.
DEFINES += QT_DEPRECATED_WARNINGS
win32: DEFINES += _USE_MATH_DEFINES
DEFINES += USE_MIPFLY_LOGGER

# You can also make your code fail to compile if you use deprecated APIs.
# In order to do so, uncomment the following line.
# You can also select to disable deprecated APIs only up to a certain version of Qt.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0


SOURCES += \
    Application/FlightModelBindings.cpp \
    Demo/DemoFlightHistory.cpp \
    Avionics/FlightSourceStateReset.cpp \
    Avionics/FlightDataRouter.cpp \
    Avionics/LiveXcSession.cpp \
    Avionics/FlightDataFrame.cpp \
    Avionics/SourceTransitionCoordinator.cpp \
    Nmea/LiveFlightDataAdapter.cpp \
    Avionics/FlightDataSession.cpp \
    Avionics/FlightDataSessionEntry.cpp \
    Utils/FlightAnalytics.cpp \
    Utils/FlightAnalyticsJobService.cpp \
    Utils/XcOptimization.cpp \
    Utils/LiveXcJobService.cpp \
    IGC/IgcReplayReader.cpp \
    IGC/IgcReplaySample.cpp \
    Application/TimezoneManager.cpp \
    Connectivity/xmodem.cpp \
    Menu/General/LanguageMenu.cpp \
    Menu/General/LocalizationMenu.cpp \
    Menu/General/TimezoneMenu.cpp \
    Menu/General/UiMenu.cpp \
    Menu/General/UnitInputMenu.cpp \
    RotatableWidget.cpp \
    Ui/Gpsstat.cpp \
    Ui/GpsStatView.cpp \
    Nmea/SatelliteState.cpp \
    Ui/VarioScaleUi.cpp \
    Utils/MagCalibrationFit.cpp \
    Utils/Wmm.cpp \
    Utils/UiFileList.cpp \
        main.cpp \
        mainui.cpp \
    NavigationUtils/Geo.cpp \
    UnitsUtils/Distance.cpp \
    Nmea/NmeaParser.cpp \
    UnitsUtils/Speed.cpp \
    UnitsUtils/BaseUnit.cpp \
    UnitsUtils/Degree.cpp \
    fonts/Arial14h.c \
    fonts/Arial15h.c \
    fonts/Arial16h.c \
    fonts/Arial18h.c \
    fonts/Arial19h.c \
    fonts/Arial22h.c \
    fonts/Arial24h.c \
    fonts/Arial29h.c \
    fonts/Arial32h.c \
    fonts/Arial34h.c \
    fonts/Arial37h.c \
    Ui/Utils/ButtonHints.cpp \
    Ui/Utils/PixelStr.cpp \
    Ui/MagicBox.cpp \
    Threads/StoppableThread.cpp \
    Hardware/SysGpio.cpp \
    Sound/VarioMixerFile.cpp \
    Sound/VarioSound.cpp \
    Sound/VarioAudioInput.cpp \
    Sound/SoundManager.cpp \
    Utils/FileList.cpp \
    Sound/SoundManagerFiles.cpp \
    Avionics/Aircraft.cpp \
    UnitsUtils/Height.cpp \
    Avionics/AircraftTemporalProcessing.cpp \
    Avionics/AircraftManager.cpp \
    DataSources/LocalServer.cpp \
    Nmea/NmeaParserManager.cpp \
    UnitsUtils/UnitManager.cpp \
    UnitsUtils/UnitConverter.cpp \
    Ui/Boxes/GndSpeedBox.cpp \
    Ui/Boxes/AvgGndSpeedBox.cpp \
    Ui/Boxes/BasicSpeedBoxXc.cpp \
    Avionics/GroundSpeedAverage.cpp \
    Ui/Utils/UiElementDescriptor.cpp \
    Ui/Utils/BoxTypographyFonts.cpp \
    Ui/Utils/BoxTypographyRenderer.cpp \
    Avionics/VarioAverage.cpp \
    Utils/CircularBuffer.cpp \
    Avionics/VarioAverageManager.cpp \
    Hardware/GpioEmulator.cpp \
    Hardware/HardwareManager.cpp \
    Hardware/DisplayPanel.cpp \
    MenuDialog.cpp \
    MenuListModel.cpp \
    Menu/EndFlightMenu.cpp \
    Menu/MainMenu.cpp \
    Ui/Boxes/BasicSpeedBox.cpp \
    Ui/DynamicUi.cpp \
    Ui/SettingsHoldController.cpp \
    Ui/BasicUiElement.cpp \
    Ui/Boxes/BasicHeightBox.cpp \
    Ui/Boxes/BasicDistanceBox.cpp \
    Ui/VarioScale.cpp \
    Avionics/TakeoffDetect.cpp \
    Avionics/LastLift.cpp \
    Avionics/TermalingDetectorManager.cpp \
    Avionics/Wind.cpp \
    Avionics/Utils/circRegression/circle.cpp \
    Avionics/Utils/circRegression/CircleFitByLevenbergMarquardtReduced.cpp \
    Avionics/Utils/circRegression/data.cpp \
    Avionics/Utils/circRegression/Utilities.cpp \
    Avionics/WindManager.cpp \
    Ui/Compass.cpp \
    Ui/Navi.cpp \
    Ui/NaviBindings.cpp \
    Ui/NaviBindingsController.cpp \
    Avionics/Glide.cpp \
    Avionics/GlideManager.cpp \
    Ui/Boxes/GlideBox.cpp \
    Ui/Boxes/GpsHeightBox.cpp \
    Hardware/TimeManager.cpp \
    IGC/IgcHeader.cpp \
    Application/ApplicationManager.cpp \
    Application/UserData.cpp \
    Avionics/Ppg.cpp \
    Ui/PpgDial.cpp \
    Avionics/PpgManager.cpp \
    Utils/PowerOffManager.cpp \
    Ui/Warning.cpp \
    Ui/ChangeLog.cpp \
    Ui/ImuCalibration.cpp \
    Ui/MagCalibration.cpp \
    Hardware/MagnetometerManager.cpp \
    Ui/AboutDialog.cpp \
    Ui/CaptionBox.cpp \
    Ui/ChooseInput.cpp \
    Ui/LabelBox.cpp \
    Ui/BorderBox.cpp \
    Ui/TimeInput.cpp \
    Ui/TextInput.cpp \
    Ui/NumericInputDecimal.cpp \
    Ui/NumericInput.cpp \
    Ui/LetterChooser.cpp \
    Ui/CoordInput.cpp \
    Ui/Battery.cpp \
    Hardware/BatteryProvider.cpp \
    Hardware/BatteryRuntime.cpp \
    Ui/Utils/BatteryPresentationBinding.cpp \
    Ui/Utils/BatteryRasterRenderer.cpp \
    Ui/BatteryGraphic.cpp \
    Ui/BatteryPercent.cpp \
    Ui/Utils/BatteryWidgetRuntime.cpp \
    Ui/Utils/BatteryWidgetXml.cpp \
    Hardware/VarioPower.cpp \
    Ui/Boxes/BasicTimeBox.cpp \
    Ui/Boxes/CurrentTimeBox.cpp \
    Ui/Boxes/ElapsedTimeBox.cpp \
    IGC/Igc.cpp \
    Ui/Boxes/TakeoffHeightDifferenceBox.cpp \
    Ui/Boxes/ThermalDistanceBox.cpp \
    Ui/Boxes/TakeoffDistanceBox.cpp \
    NavigationUtils/Elevation.cpp \
    NavigationUtils/ElevationManager.cpp \
    NavigationUtils/MbtilesElevation.cpp \
    Ui/Boxes/AglHeightBox.cpp \
    Ui/Boxes/MslHeightBox.cpp \
    Menu/Sound/SoundMenu.cpp \
    Connectivity/Updater.cpp \
    Connectivity/NetUtils.cpp \
    Menu/General/GeneralMenu.cpp \
    Menu/General/ConnectivityMenu.cpp \
    Connectivity/AccountConnectionManager.cpp \
    Menu/Sound/MixerSelectMenu.cpp \
    Menu/General/BluetoothMenu.cpp \
    Menu/General/BluetoothDeviceMenu.cpp \
    Hardware/BTUtil.cpp \
    Ui/GpsStatus.cpp \
    Ui/BnepStatus.cpp \
    Connectivity/NetStats.cpp \
    Connectivity/NetStatsManager.cpp \
    Connectivity/BnepTether.cpp \
    Menu/FlightsMenu.cpp \
    Menu/BaseMenu.cpp \
    Utils/FileUtils.cpp \
    Connectivity/IgcUploader.cpp \
    Ui/FlightAnalyticsDialog.cpp \
    Ui/GlideDetails.cpp \
    Ui/FlightPlotUi.cpp \
    IGC/IgcParser.cpp \
    Application/Version.cpp \
    Application/BuildInfo.cpp \
    Hardware/Bootloader.cpp \
    Hardware/FirmwareUpdateController.cpp \
    Menu/General/BootloaderMenu.cpp \
    Application/UpdateManager.cpp \
    Application/OsUpdateManager.cpp \
    Utils/IgcFileList.cpp \
    Utils/Exec.cpp \
    Menu/Avionics/AlgorithmsMenu.cpp \
    Menu/Avionics/AvionicsMenu.cpp \
    Menu/Avionics/WindMenu.cpp \
    Menu/Avionics/TermalingDetectMenu.cpp \
    Avionics/FlightTrail.cpp \
    Ui/TermalCentering.cpp \
    Ui/ThermalFft.cpp \
    Ui/ThermalCenterFft.cpp \
    Avionics/ThermalMap.cpp \
    Application/TermalCenteringUiSettings.cpp \
    Application/LoggingSettings.cpp \
    Utils/CrashReporter.cpp \
    Application/MapPlotUiSettings.cpp \
    Ui/MapPlot.cpp \
    Maps/MapUtils.cpp \
    Threads/AirspaceThread.cpp \
    Airspace/OpenAirParser.cpp \
    Airspace/AirspaceWarningPolicy.cpp \
    xcsoar/Math/Angle.cpp \
    xcsoar/Math/ARange.cpp \
    Ui/AirspacePlot.cpp \
    Ui/MapScaleIndicator.cpp \
    Airspace/AirspaceManager.cpp \
    Menu/Map/MapNavigationMenu.cpp \
    Menu/Map/AirspaceMenu.cpp \
    Menu/Map/AirspaceOptionsMenu.cpp \
    Menu/Map/MapMenu.cpp \
    Menu/Map/MapOptionsMenu.cpp \
    LK8000OLC/ContestMgr.cpp \
    LK8000OLC/olc.cpp \
    LK8000OLC/Tools.cpp \
    LK8000OLC/Trace.cpp \
    LK8000OLC/Utils.cpp \
    NavigationWaypoint/BoundaryFoundry.cpp \
    NavigationWaypoint/ContinuousOptimiser.cpp \
    NavigationWaypoint/WaypointFilePolicy.cpp \
    NavigationWaypoint/TakeoffCatalogue.cpp \
    NavigationWaypoint/TakeoffLocationResolver.cpp \
    Application/TakeoffLocationService.cpp \
    NavigationWaypoint/Task.cpp \
    NavigationWaypoint/TaskOptimiser.cpp \
    NavigationWaypoint/Turnpoint.cpp \
    NavigationWaypoint/TurnpointBoundary.cpp \
    NavigationWaypoint/Waypoint.cpp \
    NavigationWaypoint/WaypointManager.cpp \
    NavigationWaypoint/WptFileHandler.cpp \
    NavigationUtils/E6b.cpp \
    Avionics/Glider.cpp \
    NavigationUtils/SpeedToFly.cpp \
    NavigationUtils/Coord.cpp \
    NavigationUtils/FaiAssistCompute.cpp \
    NavigationWaypoint/TaskManager.cpp \
    Menu/Task/FaiNavigationMenu.cpp \
    Menu/Task/GoalTypeMenu.cpp \
    Menu/Task/TaskEditMenu.cpp \
    Menu/Task/TaskImportMenu.cpp \
    Menu/Task/TaskMenu.cpp \
    Menu/Task/TaskNavigationMenu.cpp \
    Menu/Task/TaskNavigationMenuTp.cpp \
    Menu/Task/TaskNavigationMenuWp.cpp \
    Menu/Task/TaskNavigationMenuZoom.cpp \
    Menu/Task/TaskTypeMenu.cpp \
    Menu/Task/TimeGatesMenu.cpp \
    Menu/Task/TurnpointEditMenu.cpp \
    Menu/Task/TurnpointMenu.cpp \
    Menu/Task/WaypointEdit.cpp \
    Menu/Task/WaypointLoad.cpp \
    Menu/Task/WaypointMenu.cpp \
    Menu/Task/WaypointSelectMenu.cpp \
    Ui/TaskPlot.cpp \
    Ui/TrianglePlot.cpp \
    LK8000OLC/OlcManager.cpp \
    Ui/Boxes/AvgClimbBox.cpp \
    Ui/Boxes/OlcDisance3TpBox.cpp \
    Ui/Boxes/TaskWpDistanceBox.cpp \
    Ui/Boxes/TaskWpCenterDistanceBox.cpp \
    Ui/Boxes/TaskGoalDistanceBox.cpp \
    Ui/Boxes/TaskFlownDistanceBox.cpp \
    Ui/Boxes/TaskTpRadiusBox.cpp \
    Ui/Boxes/TaskWpGlideBox.cpp \
    Ui/Boxes/TaskGoalGlideBox.cpp \
    Ui/Boxes/TaskWpHeightBox.cpp \
    Ui/Boxes/TaskGoalHeightBox.cpp \
    Ui/Boxes/TaskTimeGateBox.cpp \
    Ui/Boxes/TaskElapsedTimeBox.cpp \
    Ui/Boxes/BasicVerticalSpeedBox.cpp \
    Ui/Boxes/TaskAverageSpeedBox.cpp \
    Ui/Boxes/TaskSSSSpeedBox.cpp \
    Ui/Boxes/TaskActiveWpBox.cpp \
    Connectivity/BtServer.cpp \
    Connectivity/Ble/BleGattServer.cpp \
    Connectivity/Ble/BleCentralHub.cpp \
    Nmea/NmeaUtil.cpp \
    Connectivity/BtServerManager.cpp \
    Menu/General/TelemetryMenu.cpp \
    Menu/General/WiFiMenu.cpp \
    Menu/General/MenuSizeMenu.cpp \
    Menu/Map/AirspaceViolationMenu.cpp \
    Menu/Map/AirspaceListMenu.cpp \
    Connectivity/Ssid.cpp \
    Connectivity/WiFiManager.cpp \
    DataSources/RawLogger.cpp \
    Hardware/FanetPlusInterface.cpp \
    DataSources/FanetPlusBinaryParser.cpp \
    DataSources/FanetPlusManager.cpp \
    Ui/FanetPlusPlot.cpp \
    Ui/TrafficList.cpp \
    Application/VarioQSettings.cpp \
    Menu/Task/TaskOptionsMenu.cpp \
    Menu/Task/TaskInfo.cpp \
    Ui/Boxes/PilotNameBox.cpp \
    Ui/Boxes/AvgTotalClimbBox.cpp \
    Ui/Boxes/AvgTotalSinkBox.cpp \
    Ui/AltitudePlot.cpp \
    Threads/InputThread.cpp \
    Menu/General/RemoteSetupMenu.cpp \
    Connectivity/LiveTracking.cpp \
    Connectivity/ConnectivityManager.cpp \
    Connectivity/WifiService.cpp \
    Avionics/AirSpeed.cpp \
    Menu/Avionics/AirSpeedMenu.cpp \
    Ui/Boxes/TrueAirSpeedBox.cpp \
    Application/ObexProcessor.cpp \
    Ui/Boxes/HeadWindBox.cpp \
    Menu/General/FanetPlusMenu.cpp \
    Avionics/PpgCapacitiveFuel.cpp \
    Menu/Avionics/PpgMenu.cpp \
    Avionics/FlightLog.cpp \
    Avionics/FlightLogManager.cpp \
    Utils/FlightSummary.cpp \
    Utils/FlightSummaryLog.cpp \
    Utils/FlightTurnPoint.cpp

HEADERS += \
    Application/PlaybackPolicy.h \
    Application/PlatformServices.h \
    Application/FlightModelBindings.h \
    Application/PlatformBootstrap.h \
    Demo/DemoFlightHistory.h \
    Avionics/FlightSourceStateReset.h \
    Avionics/FlightDataRouter.h \
    Avionics/LiveGpsObservation.h \
    Avionics/LiveXcSession.h \
    Avionics/FlightDataFrame.h \
    Avionics/FlightAcquisition.h \
    Avionics/SourceTransitionCoordinator.h \
    Nmea/LiveFlightDataAdapter.h \
    Avionics/FlightDataSession.h \
    Utils/FlightAnalytics.h \
    Utils/FlightAnalyticsJobService.h \
    Utils/XcOptimization.h \
    Utils/LiveXcJobService.h \
    IGC/IgcReplayReader.h \
    IGC/IgcReplaySample.h \
    Sound/AudioQuiescence.h \
    Avionics/FlightWarningToken.h \
    Replay/ReplaySessionSafety.h \
    Application/TimezoneManager.h \
    Connectivity/xmodem.h \
    GlobalDefines.h \
    Menu/General/LanguageMenu.h \
    Menu/General/LocalizationMenu.h \
    Menu/General/TimezoneMenu.h \
    Menu/General/UiMenu.h \
    Menu/General/UnitInputMenu.h \
    RotatableWidget.h \
    Ui/Gpsstat.h \
    Ui/GpsStatView.h \
    Nmea/SatelliteState.h \
    Nmea/NmeaChecksum.h \
    Ui/VarioScaleUi.h \
    Utils/MagCalibrationFit.h \
    Utils/Wmm.h \
    Utils/WmmCoefficients.h \
    Utils/Matrix3X3.h \
    Utils/UiFileList.h \
        mainui.h \
    NavigationUtils/Geo.h \
    UnitsUtils/Distance.h \
    Nmea/NmeaParser.h \
    UnitsUtils/Speed.h \
    UnitsUtils/BaseUnit.h \
    UnitsUtils/Degree.h \
    Ui/Utils/ChamferUtils.h \
    Ui/Utils/ButtonHints.h \
    Ui/Utils/PixelStr.h \
    Ui/Utils/fonttables.h \
    Ui/MagicBox.h \
    Threads/StoppableThread.h \
    Threads/Fb2SPIThread.h \
    Utils/spidev.h \
    Hardware/SysGpio.h \
    Sound/VarioMixerFile.h \
    Sound/VarioSound.h \
    Sound/VarioAudioInput.h \
    Demo/DemoAudioState.h \
    Sound/SoundManager.h \
    Utils/FileList.h \
    Sound/SoundManagerFiles.h \
    Avionics/Aircraft.h \
    UnitsUtils/Height.h \
    Avionics/AircraftManager.h \
    DataSources/LocalServer.h \
    Nmea/NmeaParserManager.h \
    UnitsUtils/UnitManager.h \
    UnitsUtils/UnitConverter.h \
    Ui/Boxes/GndSpeedBox.h \
    Ui/Boxes/AvgGndSpeedBox.h \
    Avionics/GroundSpeedAverage.h \
    Ui/Utils/UiElementDescriptor.h \
    Ui/Utils/ThermalRenderingState.h \
    Ui/Utils/BoxTypographyFonts.h \
    Ui/Utils/BoxTypographyRenderer.h \
    Avionics/TemporalAverage.h \
    Avionics/VarioAverage.h \
    Utils/CircularBuffer.h \
    Avionics/VarioAverageManager.h \
    Hardware/GpioEmulator.h \
    Hardware/HardwareManager.h \
    Hardware/DisplayPanel.h \
    Ui/Utils/DisplayColors.h \
    Ui/Utils/BoxColourFlags.h \
    Ui/Utils/BoxColourScheme.h \
    Ui/Utils/UiColorMode.h \
    Ui/Utils/StatusIndicatorColours.h \
    Ui/Utils/NumericTrigger.h \
    Threads/St7306FramePacking.h \
    Threads/St7306FramebufferGeometry.h \
    Threads/St7306FrameSync.h \
    Threads/St7306DisplayReport.h \
    Threads/St7306DisplayRecovery.h \
    Threads/St7306DisplayStats.h \
    Threads/St7306FrameReference.h \
    Threads/St7306FramePresent.h \
    Threads/St7306LandscapePacking.h \
    Threads/St7306PackingCache.h \
    Threads/St7306PortraitPacking.h \
    Hardware/MipFlyOne.h \
    MenuDialog.h \
    MenuListModel.h \
    Menu/EndFlightMenu.h \
    Menu/MainMenu.h \
    Ui/Boxes/BasicSpeedBox.h \
    Ui/DynamicUi.h \
    Ui/SettingsHoldController.h \
    Ui/BasicUiElement.h \
    Ui/Boxes/BasicHeightBox.h \
    Ui/Boxes/BasicDistanceBox.h \
    Ui/VarioScale.h \
    Avionics/TakeoffDetect.h \
    Avionics/LastLift.h \
    Avionics/TermalingDetectorManager.h \
    Avionics/Wind.h \
    Avionics/Utils/circRegression/circle.h \
    Avionics/Utils/circRegression/data.h \
    Avionics/Utils/circRegression/mystuff.h \
    Avionics/Utils/circRegression/Utilities.h \
    Avionics/WindManager.h \
    Ui/Compass.h \
    Ui/Navi.h \
    Ui/NaviCenterSymbolGeometry.h \
    Ui/NaviWindIndicatorGeometry.h \
    Ui/NaviBindings.h \
    Avionics/Glide.h \
    Avionics/GlideManager.h \
    Ui/Boxes/GlideBox.h \
    Ui/Boxes/GpsHeightBox.h \
    Hardware/TimeManager.h \
    IGC/IgcHeader.h \
    Application/ApplicationManager.h \
    Application/UserData.h \
    Avionics/Ppg.h \
    Ui/PpgDial.h \
    Avionics/PpgManager.h \
    Utils/PowerOffManager.h \
    Ui/Warning.h \
    Ui/ChangeLog.h \
    Ui/ImuCalibration.h \
    Ui/MagCalibration.h \
    Hardware/MagnetometerManager.h \
    Ui/AboutDialog.h \
    Ui/CaptionBox.h \
    Ui/LabelBox.h \
    Ui/BorderBox.h \
    Ui/ChooseInput.h \
    Ui/TimeInput.h \
    Ui/TextInput.h \
    Ui/NumericInput.h \
    Ui/NumericInputDecimal.h \
    Ui/LetterChooser.h \
    Ui/CoordInput.h \
    Ui/Battery.h \
    Hardware/BatteryProvider.h \
    Hardware/BatteryRuntime.h \
    Ui/Utils/BatteryPresentationBinding.h \
    Ui/Utils/BatteryRasterRenderer.h \
    Ui/BatteryGraphic.h \
    Ui/BatteryPercent.h \
    Ui/Utils/BatteryWidgetSupport.h \
    Ui/Utils/BatteryWidgetXml.h \
    Ui/Utils/BatteryRasterData/Glyphs.h \
    Hardware/BatterySoc.h \
    Hardware/VarioPower.h \
    Ui/Boxes/BasicTimeBox.h \
    Ui/Boxes/CurrentTimeBox.h \
    Ui/Boxes/ElapsedTimeBox.h \
    IGC/Igc.h \
    Ui/Boxes/TakeoffHeightDifferenceBox.h \
    Ui/Boxes/ThermalDistanceBox.h \
    Ui/Boxes/TakeoffDistanceBox.h \
    NavigationUtils/Elevation.h \
    NavigationUtils/ElevationManager.h \
    NavigationUtils/MbtilesElevation.h \
    Ui/Boxes/AglHeightBox.h \
    Ui/Boxes/MslHeightBox.h \
    Menu/Sound/SoundMenu.h \
    Connectivity/Updater.h \
    Connectivity/NetUtils.h \
    Menu/General/GeneralMenu.h \
    Menu/General/ConnectivityMenu.h \
    Connectivity/AccountConnectionManager.h \
    Menu/Sound/MixerSelectMenu.h \
    Menu/General/BluetoothMenu.h \
    Menu/General/BluetoothDeviceMenu.h \
    Hardware/BTUtil.h \
    Ui/GpsStatus.h \
    Ui/BnepStatus.h \
    Connectivity/NetStats.h \
    Connectivity/NetStatsManager.h \
    Connectivity/BnepTether.h \
    Menu/FlightsMenu.h \
    Menu/BaseMenu.h \
    Utils/FileUtils.h \
    Connectivity/IgcUploader.h \
    Ui/FlightAnalyticsDialog.h \
    Ui/GlideDetails.h \
    Ui/FlightPlotUi.h \
    IGC/IgcParser.h \
    Application/Version.h \
    Application/BuildInfo.h \
    Hardware/Bootloader.h \
    Hardware/FirmwareUpdateController.h \
    Menu/General/BootloaderMenu.h \
    Application/UpdateManager.h \
    Application/OsUpdateManager.h \
    Utils/IgcFileList.h \
    Utils/Exec.h \
    Menu/Avionics/AlgorithmsMenu.h \
    Menu/Avionics/AvionicsMenu.h \
    Menu/Avionics/WindMenu.h \
    Menu/Avionics/TermalingDetectMenu.h \
    Avionics/FlightTrail.h \
    Ui/TermalCentering.h \
    Ui/ThermalFft.h \
    Ui/ThermalCenterFft.h \
    Avionics/ThermalMap.h \
    Application/TermalCenteringUiSettings.h \
    Application/LoggingSettings.h \
    Utils/CrashReporter.h \
    Application/MapPlotUiSettings.h \
    Ui/MapPlot.h \
    Maps/MapUtils.h \
    Threads/AirspaceThread.h \
    Airspace/OpenAirParser.h \
    Airspace/AirspaceWarningPolicy.h \
    xcsoar/Math/Angle.hpp \
    xcsoar/Math/ARange.hpp \
    xcsoar/Math/Constants.hpp \
    xcsoar/Math/FastTrig.hpp \
    xcsoar/Math/Point2D.hpp \
    xcsoar/Math/Trig.hpp \
    xcsoar/Math/Util.hpp \
    xcsoar/Compiler.h \
    Ui/AirspacePlot.h \
    Ui/MapScaleIndicator.h \
    Airspace/AirspaceManager.h \
    Menu/Map/MapNavigationMenu.h \
    Menu/Map/AirspaceMenu.h \
    Menu/Map/AirspaceOptionsMenu.h \
    Menu/Map/MapMenu.h \
    Menu/Map/MapOptionsMenu.h \
    LK8000OLC/ContestMgr.h \
    LK8000OLC/olc.h \
    LK8000OLC/PointGPS.h \
    LK8000OLC/Tools.h \
    LK8000OLC/Trace.h \
    LK8000OLC/Utils.h \
    NavigationWaypoint/BoundaryFoundry.h \
    NavigationWaypoint/ContinuousOptimiser.h \
    NavigationWaypoint/WaypointFilePolicy.h \
    NavigationWaypoint/TakeoffCatalogue.h \
    NavigationWaypoint/TakeoffLocationResolver.h \
    Application/TakeoffLocationService.h \
    NavigationWaypoint/Task.h \
    NavigationWaypoint/TaskOptimiser.h \
    NavigationWaypoint/Turnpoint.h \
    NavigationWaypoint/TurnpointBoundary.h \
    NavigationWaypoint/Waypoint.h \
    NavigationWaypoint/WaypointManager.h \
    NavigationWaypoint/WptFileHandler.h \
    NavigationUtils/E6b.h \
    Avionics/Glider.h \
    NavigationUtils/SpeedToFly.h \
    NavigationUtils/FaiAssistCompute.h \
    NavigationWaypoint/TaskManager.h \
    Menu/Task/FaiNavigationMenu.h \
    Menu/Task/GoalTypeMenu.h \
    Menu/Task/TaskEditMenu.h \
    Menu/Task/TaskImportMenu.h \
    Menu/Task/TaskMenu.h \
    Menu/Task/TaskNavigationMenu.h \
    Menu/Task/TaskNavigationMenuTp.h \
    Menu/Task/TaskNavigationMenuWp.h \
    Menu/Task/TaskNavigationMenuZoom.h \
    Menu/Task/TaskTypeMenu.h \
    Menu/Task/TimeGatesMenu.h \
    Menu/Task/TurnpointEditMenu.h \
    Menu/Task/TurnpointMenu.h \
    Menu/Task/WaypointEdit.h \
    Menu/Task/WaypointLoad.h \
    Menu/Task/WaypointMenu.h \
    Menu/Task/WaypointSelectMenu.h \
    Ui/TaskPlot.h \
    Ui/TrianglePlot.h \
    LK8000OLC/OlcManager.h \
    Ui/Boxes/Boxes.h \
    Ui/Boxes/AvgClimbBox.h \
    Ui/Boxes/OlcDisance3TpBox.h \
    Ui/Boxes/TaskWpDistanceBox.h \
    Ui/Boxes/TaskWpCenterDistanceBox.h \
    Ui/Boxes/TaskGoalDistanceBox.h \
    Ui/Boxes/TaskFlownDistanceBox.h \
    Ui/Boxes/TaskTpRadiusBox.h \
    Ui/Boxes/TaskWpGlideBox.h \
    Ui/Boxes/TaskGoalGlideBox.h \
    Ui/Boxes/TaskWpHeightBox.h \
    Ui/Boxes/TaskGoalHeightBox.h \
    Ui/Boxes/TaskTimeGateBox.h \
    Ui/Boxes/TaskElapsedTimeBox.h \
    Ui/Boxes/BasicVerticalSpeedBox.h \
    Ui/Boxes/TaskAverageSpeedBox.h \
    Ui/Boxes/TaskSSSSpeedBox.h \
    Ui/Boxes/TaskActiveWpBox.h \
    Connectivity/BtServer.h \
    Connectivity/Ble/BleGattServer.h \
    Connectivity/Ble/BleCentralHub.h \
    Connectivity/Ble/BleSerialProfile.h \
    Connectivity/Ble/BleUuids.h \
    Nmea/NmeaUtil.h \
    Connectivity/BtServerManager.h \
    Menu/General/TelemetryMenu.h \
    Menu/General/WiFiMenu.h \
    Menu/General/MenuSizeMenu.h \
    Menu/Map/AirspaceViolationMenu.h \
    Menu/Map/AirspaceListMenu.h \
    Connectivity/Ssid.h \
    Connectivity/WiFiManager.h \
    DataSources/RawLogger.h \
    Hardware/FanetPlusInterface.h \
    DataSources/FanetPlusBinaryParser.h \
    DataSources/FanetPlusManager.h \
    Ui/FanetPlusPlot.h \
    Ui/TrafficList.h \
    Application/VarioQSettings.h \
    Menu/Task/TaskOptionsMenu.h \
    Menu/Task/TaskInfo.h \
    Ui/Boxes/PilotNameBox.h \
    Ui/Boxes/AvgTotalClimbBox.h \
    Ui/Boxes/AvgTotalSinkBox.h \
    Ui/AltitudePlot.h \
    Threads/InputThread.h \
    Menu/General/RemoteSetupMenu.h \
    Connectivity/LiveTracking.h \
    Connectivity/ConnectivityManager.h \
    Connectivity/WifiService.h \
    Connectivity/WifiIdlePolicy.h \
    Avionics/AirSpeed.h \
    Menu/Avionics/AirSpeedMenu.h \
    Ui/Boxes/TrueAirSpeedBox.h \
    Application/ObexProcessor.h \
    Ui/Boxes/HeadWindBox.h \
    Menu/General/FanetPlusMenu.h \
    Avionics/PpgCapacitiveFuel.h \
    Menu/Avionics/PpgMenu.h \
    Avionics/FlightLog.h \
    Avionics/FlightLogManager.h \
    Utils/FlightSummary.h \
    Utils/FlightSummaryLog.h \
    Utils/FlightTurnPoint.h

FORMS += \
        mainui.ui \
    MenuDialog.ui \
    Ui/Warning.ui \
    Ui/ChooseInput.ui \
    Ui/CaptionBox.ui \
    Ui/TimeInput.ui \
    Ui/TextInput.ui \
    Ui/NumericInput.ui \
    Ui/NumericInputDecimal.ui \
    Ui/LetterChooser.ui \
    Ui/CoordInput.ui \
    Ui/FlightAnalyticsDialog.ui \
    Ui/GlideDetails.ui

unix:!macx: LIBS += -lasound -lcrypto -lrt

RESOURCES += resources.qrc Ui/Utils/BatteryRasterData/licenses.qrc

TRANSLATIONS = french.ts swedish.ts italian.ts german.ts turkish.ts spanish.ts


# Crash reports must be readable without keeping the binary from every deploy:
# -rdynamic puts the application's symbols in .dynsym so backtrace_symbols_fd()
# can name the functions at crash time, and --build-id stamps the binary so a
# report can still be tied to a build when file:line is wanted.
unix: QMAKE_LFLAGS += -rdynamic -Wl,--build-id=sha1

# An include file must not change source lookup relative to its own directory.
for(path, SOURCES): VARIOQT_SHARED_SOURCES += $$absolute_path($$path, $$VARIOQT_SOURCE_ROOT)
for(path, HEADERS): VARIOQT_SHARED_HEADERS += $$absolute_path($$path, $$VARIOQT_SOURCE_ROOT)
for(path, FORMS): VARIOQT_SHARED_FORMS += $$absolute_path($$path, $$VARIOQT_SOURCE_ROOT)
for(path, RESOURCES): VARIOQT_SHARED_RESOURCES += $$absolute_path($$path, $$VARIOQT_SOURCE_ROOT)
SOURCES = $$VARIOQT_SHARED_SOURCES
HEADERS = $$VARIOQT_SHARED_HEADERS
FORMS = $$VARIOQT_SHARED_FORMS
RESOURCES = $$VARIOQT_SHARED_RESOURCES


# BUILD-ID: build identification, regenerated by every make (never reused from an earlier
# build). The generator needs a POSIX sh, coreutils and, for a Git checkout, git; it writes
# "unknown" rather than guessing. See build/buildinfo.sh for how the source is identified
# and how SOURCE_DATE_EPOCH is treated.
BUILDINFO_ROOT = $$clean_path($$VARIOQT_SOURCE_ROOT/..)   # repository root: holds SOURCE_IDENTITY
BUILDINFO_CPP = $$OUT_PWD/buildinfo_generated.cpp
buildinfo_generate.target = $$BUILDINFO_CPP
buildinfo_generate.depends = FORCE
buildinfo_generate.commands = sh $$shell_quote($$PWD/buildinfo.sh) $$shell_quote($$BUILDINFO_ROOT) $$shell_quote($$BUILDINFO_CPP)
QMAKE_EXTRA_TARGETS += buildinfo_generate
GENERATED_SOURCES += $$BUILDINFO_CPP
