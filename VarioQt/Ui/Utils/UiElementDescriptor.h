#ifndef UIELEMENTDESCRIPTOR_H
#define UIELEMENTDESCRIPTOR_H

#include <QPoint>
#include <QString>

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
};

#endif // UIELEMENTDESCRIPTOR_H
