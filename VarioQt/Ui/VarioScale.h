#ifndef VARIOSCALE_H
#define VARIOSCALE_H

#include "BasicUiElement.h"
#include "Ui/Utils/UiElementDescriptor.h"

#include "Avionics/AircraftManager.h"
#include "Avionics/VarioAverageManager.h"

class VarioScale : public BasicUiElement
{
public:
    VarioScale(UiElementDescriptor uiDescriptor, QWidget *parent);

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
    void resizeEvent(QResizeEvent *event);
    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;

private slots:
    int mFontSizeLargeText = 22;
    int mFontSizeSmallText = 18;
    int mFontSizeAverage = 22;
    int mStep = 0;
    int mX = 20;
    int mBarWidth = 40;
    int mBarHeight = 0;

    void processVerticalSpeed(Speed vSpeed);

};

#endif // VARIOSCALE_H
