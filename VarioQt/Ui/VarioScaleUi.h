#ifndef VARIOSCALEUI_H
#define VARIOSCALEUI_H

#include "BasicUiElement.h"
#include "Ui/Utils/UiElementDescriptor.h"
#include "UnitsUtils/Speed.h"

class VarioScaleUi : public BasicUiElement
{
public:
    VarioScaleUi(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    void drawBar(QPainter &painter);

    UiElementDescriptor mUiElementDescriptor;
    Speed mVerticalSpeed;
    Speed mAverage;
    Speed mAverageMax;
    Speed mAverageMin;
    float mVarioValueMax = 0.0;
    float mVarioValueAvg = 0.0;
    float mVarioValueMin = 0.0;
    int mCmps;
    int mStart;

protected:
    void resizeEvent(QResizeEvent *event) Q_DECL_OVERRIDE;
    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;

    virtual Speed passAverage()=0;
    virtual Speed passAverageMax()=0;
    virtual Speed passAverageMin()=0;
    virtual Speed passAverageClimb()=0;
    virtual Speed passAverageSink()=0;

    int mFontSizeLargeText = 22;
    int mFontSizeSmallText = 18;
    int mFontSizeAverage = 22;
    int mStep = 0;
    int mX = 20;
    int mBarWidth = 40;
    int mBarHeight = 0;

public slots:
    void processVerticalSpeed(Speed vSpeed);

};

#endif // VARIOSCALE_H
