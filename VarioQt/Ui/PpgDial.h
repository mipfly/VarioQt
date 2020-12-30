#ifndef PPGDIAL_H
#define PPGDIAL_H

#include "BasicUiElement.h"
#include "Utils/UiElementDescriptor.h"

class PpgDial : public BasicUiElement
{
    UiElementDescriptor mUiElementDescriptor;
    int mRpm = 0;
    int mConsumption;
    void drawRpmMarks(int maxRpm, QPainter &painter);
    void drawFuelLevel(float levelPercentage,QPainter &painter);
public:
    PpgDial(UiElementDescriptor uiDescriptor, QWidget *parent);

protected:
    void resizeEvent(QResizeEvent *event);
    void paintEvent(QPaintEvent *event);

public slots:
    void setRpm(int rpm);
    void setConsumption(int consumption);
};

#endif // PPGDIAL_H
