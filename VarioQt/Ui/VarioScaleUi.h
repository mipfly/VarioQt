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
    int mFontSizeAverage   = 22;
    int mStep     = 0;
    int mX        = 20;
    int mBarWidth = 40;
    int mBarHeight = 0;

    /*
     * Set in resizeEvent() — true when the text area to the left of the bar
     * is wide enough to display all labels.  When false, the bar expands to
     * fill the entire widget width and all text/triangles are suppressed.
     * Mirrors the JS `barOnly` flag in Vario.js.
     */
    bool mTextVisible = true;

public slots:
    void processVerticalSpeed(Speed vSpeed);

};

#endif // VARIOSCALE_H
