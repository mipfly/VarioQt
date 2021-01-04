#ifndef UIELEMENTDESCRIPTOR_H
#define UIELEMENTDESCRIPTOR_H

#include <QPoint>
#include <QString>

class UiElementDescriptor
{
public:
    UiElementDescriptor();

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
