#ifndef UIELEMENTDESCRIPTOR_H
#define UIELEMENTDESCRIPTOR_H

#include <QPoint>
#include <QString>
#include "Hardware/DisplayPanel.h"
#include "Ui/Utils/UiColorMode.h"

class UiElementDescriptor
{
public:
    // Stable configuration identifiers. Rendering remains legacy until a later phase.
    enum class NumericFont {
        Legacy = 0,
        RobotoCondensedBold = 1,
        BarlowCondensedBold = 2,
        DejaVuCondensedBold = 3
    };
    enum class ValueLayout {
        Legacy = 0,
        CenteredInlineUnit = 1
    };
    // M7D.1 MagicBox colour roles (Ui/Utils/BoxColourScheme.h); Unset = absent or invalid.
    enum class BoxColour {
        Unset = 0,
        White,
        Black,
        Red,
        WarmWhite
    };
    // M7D numeric trigger (Ui/Utils/NumericTrigger.h); None = absent or invalid.
    enum class NumericTrigger {
        None = 0,
        ValueBelow,
        ValueAbove
    };

    UiElementDescriptor();

    NumericFont numericFont;
    ValueLayout valueLayout;

    QPoint possition;
    int height;
    int with;
    bool border;
    QString caption;
    int size;
    QString unit;
    QString baseUnit;
    bool hideUnit;

    int unitHeight;
    int valueHeight;

    QString extra1;
    QString extra2;

    BoxColour captionFg = BoxColour::Unset;
    BoxColour captionBg = BoxColour::Unset;
    BoxColour valueFg = BoxColour::Unset;
    BoxColour valueBg = BoxColour::Unset;
    // M7D conditional roles, applied over the roles above while the trigger
    // is active. The threshold is in the Box's display unit.
    NumericTrigger trigger = NumericTrigger::None;
    double triggerThreshold = 0;
    BoxColour triggerCaptionFg = BoxColour::Unset;
    BoxColour triggerCaptionBg = BoxColour::Unset;
    BoxColour triggerValueFg = BoxColour::Unset;
    BoxColour triggerValueBg = BoxColour::Unset;
    // COL-4 optional Compass indicator colour roles.
    BoxColour waypointColor = BoxColour::Unset;
    BoxColour optimizedColor = BoxColour::Unset;
    BoxColour thermalColor = BoxColour::Unset;
    BoxColour windColor = BoxColour::Unset;
    // COL-5 optional VarioScaleUi & ThermalPlot colour roles.
    BoxColour climbColor = BoxColour::Unset;
    BoxColour sinkColor = BoxColour::Unset;
    BoxColour maxColor = BoxColour::Unset;
    BoxColour avgColor = BoxColour::Unset;
    BoxColour minColor = BoxColour::Unset;
    BoxColour strongClimbColor = BoxColour::Unset;
    BoxColour trailColor = BoxColour::Unset;
    BoxColour gliderColor = BoxColour::Unset;
    // COL-7B optional remaining graphical widget colour roles.
    BoxColour violationColor = BoxColour::Unset;
    BoxColour airspaceColor = BoxColour::Unset;
    BoxColour trafficAboveColor = BoxColour::Unset;
    BoxColour triangleColor = BoxColour::Unset;
    double strongClimbThreshold = 1.0;
    // Inputs of the explicit-colour display adaptation. DynamicUi sets the
    // panel when an explicit colour is present; the driver's dark theme is
    // never enabled in production (Fb2SPIThread::setDarkTheme has no caller).
    DisplayPanelType colourPanel = DisplayPanelType::Mono;
    UiColorMode colorMode = UiColorMode::Legacy;
    bool colourDarkTheme = false;
};

#endif // UIELEMENTDESCRIPTOR_H
