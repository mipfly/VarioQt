#ifndef UIELEMENTDESCRIPTOR_H
#define UIELEMENTDESCRIPTOR_H

#include <QPoint>
#include <QString>
#include "Hardware/DisplayPanel.h"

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
    // Inputs of the explicit-colour display adaptation. DynamicUi sets the
    // panel when an explicit colour is present; the driver's dark theme is
    // never enabled in production (Fb2SPIThread::setDarkTheme has no caller).
    DisplayPanelType colourPanel = DisplayPanelType::Mono;
    bool colourDarkTheme = false;
};

#endif // UIELEMENTDESCRIPTOR_H
