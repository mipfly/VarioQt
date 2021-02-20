#ifndef TERMALCENTERING_H
#define TERMALCENTERING_H

#include "BasicUiElement.h"
#include "Ui/Utils/UiElementDescriptor.h"
#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Speed.h"

class TermalCentering : public BasicUiElement
{
public:
    TermalCentering(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    UiElementDescriptor mUiElementDescriptor;
    Angle mCourse;
    Speed mVerticalSpeed;

    static double mMetersToPixels;
    int mDrawPostscaleOffset=0;

    QPixmap mWindSockImg;

    void paintEvent(QPaintEvent *event)override;

public slots:
    void pushCourse(Angle course);
};

#endif // TERMALCENTERING_H
