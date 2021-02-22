#-------------------------------------------------
#
# Project created by QtCreator 2020-11-10T13:29:52
#
#-------------------------------------------------

QT       += core gui bluetooth network multimedia positioning serialport sql

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

TARGET = VarioQt
TEMPLATE = app

QMAKE_CXXFLAGS += -std=c++11
QMAKE_CXXFLAGS += -Wno-int-to-pointer-cast
QMAKE_CXXFLAGS += -Wno-unused-result
QMAKE_CXXFLAGS += -Wno-deprecated-declarations
#CONFIG += object_parallel_to_source

# The following define makes your compiler emit warnings if you use
# any feature of Qt which has been marked as deprecated (the exact warnings
# depend on your compiler). Please consult the documentation of the
# deprecated API in order to know how to port your code away from it.
DEFINES += QT_DEPRECATED_WARNINGS
DEFINES += USE_MIPFLY_LOGGER

# You can also make your code fail to compile if you use deprecated APIs.
# In order to do so, uncomment the following line.
# You can also select to disable deprecated APIs only up to a certain version of Qt.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0


SOURCES += \
    Application/TimezoneManager.cpp \
    Menu/General/LanguageMenu.cpp \
    Menu/General/LocalizationMenu.cpp \
    Menu/General/TimezoneMenu.cpp \
    Menu/General/UiMenu.cpp \
    Menu/General/UnitInputMenu.cpp \
    Ui/VarioScaleUi.cpp \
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
    Ui/Utils/PixelStr.cpp \
    Ui/MagicBox.cpp \
    Threads/StoppableThread.cpp \
    Threads/Fb2SPIThread.cpp \
    Hardware/SysGpio.cpp \
    Sound/VarioMixerFile.cpp \
    Sound/VarioSound.cpp \
    Sound/SoundManager.cpp \
    Sound/SoundMixer.cpp \
    Utils/FileList.cpp \
    Sound/SoundManagerFiles.cpp \
    Avionics/Aircraft.cpp \
    UnitsUtils/Height.cpp \
    Avionics/AircraftManager.cpp \
    DataSources/LocalServer.cpp \
    Nmea/NmeaParserManager.cpp \
    UnitsUtils/UnitManager.cpp \
    UnitsUtils/UnitConverter.cpp \
    Ui/Boxes/GndSpeedBox.cpp \
    Ui/Utils/UiElementDescriptor.cpp \
    Avionics/VarioAverage.cpp \
    Utils/CircularBuffer.cpp \
    Avionics/VarioAverageManager.cpp \
    Hardware/GpioEmulator.cpp \
    Hardware/HardwareManager.cpp \
    MenuDialog.cpp \
    MenuListModel.cpp \
    Menu/MainMenu.cpp \
    Ui/Boxes/BasicSpeedBox.cpp \
    Ui/DynamicUi.cpp \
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
    Avionics/Glide.cpp \
    Avionics/GlideManager.cpp \
    Ui/Boxes/GlideBox.cpp \
    Ui/Boxes/GpsHeightBox.cpp \
    Hardware/TimeManager.cpp \
    IGC/IgcHeader.cpp \
    Application/ApplicationManager.cpp \
    Application/UserData.cpp \
    DataSources/BluetoothPrometeusInterface.cpp \
    Avionics/Ppg.cpp \
    Ui/PpgDial.cpp \
    Avionics/PpgManager.cpp \
    Utils/PowerOffManager.cpp \
    Ui/Warning.cpp \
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
    Menu/FlightsMenu.cpp \
    Menu/BaseMenu.cpp \
    Utils/FileUtils.cpp \
    Connectivity/IgcUploader.cpp \
    Ui/GlideDetails.cpp \
    Ui/FlightPlotUi.cpp \
    IGC/IgcParser.cpp \
    Application/Version.cpp \
    Hardware/Bootloader.cpp \
    Menu/General/BootloaderMenu.cpp \
    Application/UpdateManager.cpp \
    Utils/IgcFileList.cpp \
    Utils/Exec.cpp \
    Menu/Avionics/AlgorithmsMenu.cpp \
    Menu/Avionics/AvionicsMenu.cpp \
    Menu/Avionics/WindMenu.cpp \
    Menu/Avionics/TermalingDetectMenu.cpp \
    Avionics/FlightTrail.cpp \
    Ui/TermalCentering.cpp \
    Application/TermalCenteringUiSettings.cpp \
    Application/MapPlotUiSettings.cpp \
    Ui/MapPlot.cpp \
    Maps/MapUtils.cpp \
    Threads/AirspaceThread.cpp \
    Airspace/OpenAirParser.cpp \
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
    Ui/Boxes/AvgClimbBox.cpp

HEADERS += \
    Application/TimezoneManager.h \
    Menu/General/LanguageMenu.h \
    Menu/General/LocalizationMenu.h \
    Menu/General/TimezoneMenu.h \
    Menu/General/UiMenu.h \
    Menu/General/UnitInputMenu.h \
    Ui/VarioScaleUi.h \
    Utils/UiFileList.h \
        mainui.h \
    NavigationUtils/Geo.h \
    UnitsUtils/Distance.h \
    Nmea/NmeaParser.h \
    UnitsUtils/Speed.h \
    UnitsUtils/BaseUnit.h \
    UnitsUtils/Degree.h \
    Ui/Utils/PixelStr.h \
    Ui/Utils/fonttables.h \
    Ui/MagicBox.h \
    Threads/StoppableThread.h \
    Threads/Fb2SPIThread.h \
    Utils/spidev.h \
    Hardware/SysGpio.h \
    Sound/VarioMixerFile.h \
    Sound/VarioSound.h \
    Sound/SoundManager.h \
    Sound/SoundMixer.h \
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
    Ui/Utils/UiElementDescriptor.h \
    Avionics/VarioAverage.h \
    Utils/CircularBuffer.h \
    Avionics/VarioAverageManager.h \
    Hardware/GpioEmulator.h \
    Hardware/HardwareManager.h \
    Hardware/MipFlyOne.h \
    MenuDialog.h \
    MenuListModel.h \
    Menu/MainMenu.h \
    Ui/Boxes/BasicSpeedBox.h \
    Ui/DynamicUi.h \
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
    Avionics/Glide.h \
    Avionics/GlideManager.h \
    Ui/Boxes/GlideBox.h \
    Ui/Boxes/GpsHeightBox.h \
    Hardware/TimeManager.h \
    IGC/IgcHeader.h \
    Application/ApplicationManager.h \
    Application/UserData.h \
    DataSources/BluetoothPrometeusInterface.h \
    Avionics/Ppg.h \
    Ui/PpgDial.h \
    Avionics/PpgManager.h \
    Utils/PowerOffManager.h \
    Ui/Warning.h \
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
    Menu/FlightsMenu.h \
    Menu/BaseMenu.h \
    Utils/FileUtils.h \
    Connectivity/IgcUploader.h \
    Ui/GlideDetails.h \
    Ui/FlightPlotUi.h \
    IGC/IgcParser.h \
    Application/Version.h \
    Hardware/Bootloader.h \
    Menu/General/BootloaderMenu.h \
    Application/UpdateManager.h \
    Utils/IgcFileList.h \
    Utils/Exec.h \
    Menu/Avionics/AlgorithmsMenu.h \
    Menu/Avionics/AvionicsMenu.h \
    Menu/Avionics/WindMenu.h \
    Menu/Avionics/TermalingDetectMenu.h \
    Avionics/FlightTrail.h \
    Ui/TermalCentering.h \
    Application/TermalCenteringUiSettings.h \
    Application/MapPlotUiSettings.h \
    Ui/MapPlot.h \
    Maps/MapUtils.h \
    Threads/AirspaceThread.h \
    Airspace/OpenAirParser.h \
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
    Ui/Boxes/AvgClimbBox.h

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
    Ui/GlideDetails.ui

unix:!macx: LIBS += -lasound -lcrypto

TRANSLATIONS = french.ts swedish.ts italian.ts german.ts turkish.ts
