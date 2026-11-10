#ifndef VARIOSCALEUI_H
#define VARIOSCALEUI_H

#include "BasicUiElement.h"
#include "Ui/Utils/UiElementDescriptor.h"
#include "Ui/Utils/ChamferUtils.h"
#include "UnitsUtils/Speed.h"

// Whether a device chamfer intersects a specific corner of the bar rect,
// and where the chamfer diagonal crosses the two affected edges.
struct BarCornerChamfer {
    bool active = false;
    int  px = 0;  // topX (TL/TR) or botX (BL/BR) — entry on horizontal edge
    int  py = 0;  // leftY (TL/BL) or rightY (TR/BR) — exit on vertical edge
};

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
    int mCmps = 0;
    int mStart = 0;

protected:
    void resizeEvent(QResizeEvent *event) Q_DECL_OVERRIDE;
    void moveEvent(QMoveEvent *event) Q_DECL_OVERRIDE;
    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;

    virtual bool optionalStatisticsAvailable() const { return true; }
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

    bool mTextVisible = true;

    // Chamfer state — recomputed in resizeEvent/moveEvent
    QVector<LocalChamfer> mLocalChamfers;
    BarCornerChamfer mBarTL, mBarTR, mBarBL, mBarBR;
    int mMaxTextY    = 1;
    int mMinTextEndY = 0;

private:
    void recomputeChamfers();

public slots:
    void processVerticalSpeed(Speed vSpeed);

};

#endif // VARIOSCALE_H
