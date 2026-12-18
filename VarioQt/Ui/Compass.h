#ifndef COMPASS_H
#define COMPASS_H

#include "BasicUiElement.h"
#include <QElapsedTimer>
#include "Utils/UiElementDescriptor.h"
#include "Utils/ChamferUtils.h"

#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Speed.h"

class Compass : public BasicUiElement
{
public:
    Compass(UiElementDescriptor uiDescriptor, QWidget *parent);

public slots:
    void setWindSpeed(Speed speed);
    void setCourse(Angle course);
    void setWindDir(Angle dir);
    void setThermalDir(Angle dir);
private:
    UiElementDescriptor mUiElementDescriptor;
#ifdef VARIOQT_DESKTOP_IGC
    bool desktopReplayContext() const;
    void refreshDesktopReplay();
    bool mDesktopWaypointAvailable = false, mDesktopOptimizedAvailable = false;
    bool mDesktopLiftAvailable = false, mDesktopWindDirectionAvailable = false;
#endif
    bool waypointAvailable(bool optimized = false) const;
    bool liftAvailable() const;
    bool windDirectionAvailable() const;
    void refreshLiveState();
    void resetCachedIndicators();

    bool mCourseValid = false;
    // Calibrated magnetometer: a north triangle inside the course-up dial
    bool mMagHeading = false;
    double mMagHeadingRad = 0.0;
    bool dialValid() const { return mCourseValid; }
    // Drift = course - heading, smoothed (~2 s); shown when moving
    double mDriftDeg = 0.0;
    bool mDriftValid = false, mDriftHave = false;
    QElapsedTimer mDriftClock;
    bool mLiveWaypointAvailable = false;
    bool mLiveOptimizedAvailable = false;
    bool mLiveLiftAvailable = false;
    bool mLiveWindDirectionAvailable = false;

    Angle mWaypointDirection = Angle::fromDegrees(90);
    Angle mWaypointDirectionOptimised = Angle::fromDegrees(90);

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
    void drawLetters(QPainter &painter, const QVector<LocalChamfer> &lc);
    void drawArrow(QPainter &painter);
    void drawNorthArrow(QPainter &painter);
    void drawDrift(QPainter &painter);
    void drawTaskArrow(QPainter &painter);
    QColor indicatorColor(UiElementDescriptor::BoxColour color) const;
protected:
    void resizeEvent(QResizeEvent *event);
    void paintEvent(QPaintEvent *event);
};

#endif // COMPASS_H
