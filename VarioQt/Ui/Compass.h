#ifndef COMPASS_H
#define COMPASS_H

#include "BasicUiElement.h"
#include "Utils/UiElementDescriptor.h"

#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Speed.h"

class Compass : public BasicUiElement
{
public:
    Compass(UiElementDescriptor uiDescriptor, QWidget *parent);

public slots:
    void setWindSpeed(Speed speed);
    void setCourse(Degree course);
    void setWindDir(Degree dir);
    void setThermalDir(Degree dir);
private:
    UiElementDescriptor mUiElementDescriptor;

    Degree mWaypointDirection = Degree::fromDegrees(90);
    Degree mWaypointDirectionOptimised = Degree::fromDegrees(90);

    float mHeadingRad = 0.0;
    float mWindDirectionRad = 0.0;
    float mThermalDirectionRad = 10.0;

    int mWindDegrees;
    int mHeadingDegrees;

    int _xc;
    int _yc;
    int _r1;
    int _r2;
    int _h1;
    int _h2;
    int _h3;
    int _wd;

    int mCircleSpacing;
    int  mFontSizeSmallText;
    int  mFontSizeLargeText;

    int mBottom = 20;
    int mRight = 15;

    QString mWindSpeedStr;
    QString mWindDirectionStr;
    QString mCourseStr;

    void drawCircles(QPainter &painter);
    void drawLetters(QPainter &painter);
    void drawArrow(QPainter &painter);
    void drawTaskArrow(QPainter &painter);
protected:
    void resizeEvent(QResizeEvent *event);
    void paintEvent(QPaintEvent *event);
};

#endif // COMPASS_H
