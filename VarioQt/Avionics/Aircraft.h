#ifndef AIRCRAFT_H
#define AIRCRAFT_H

#include <QObject>
#include <QTime>

#include "NavigationUtils/Coord.h"
#include "UnitsUtils/Speed.h"
#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Distance.h"
#include "UnitsUtils/Height.h"
#include "Avionics/AirSpeed.h"

class Aircraft : public QObject
{
    Q_OBJECT
public:
    explicit Aircraft(QObject *parent = nullptr);
    Coord coord() const;
    Speed speed() const;
    Angle course() const;
    Height gpsHeight() const;
    Height mslHeight() const;
    Speed tas() const;
    Speed verticalSpeed() const;
    Coord takeoffCoord() const;
    QTime takeoffTime() const;

    QTime landTime() const;

    Height takeoffHeight() const;
    AirSpeed airSpeed;
    Height maxGpsHeight() const;

private:
    Coord mCoord;
    Coord mTakeoffCoord;
    Speed mSpeed;
    Speed mVerticalSpeed;
    Angle mCourse;
    Height mGpsHeight;
    Height mMaxGpsHeight;
    Height mMslHeight;
    Height mTakeoffHeight;
    QTime mTakeoffTime;
    QTime mLandTime;

signals:
    void coordChanged(Coord coord);
    void speedChanged(Speed speed);
    void verticalSpeedChanged(Speed speed);
    void cmpsChanged(int cmps);
    void courseChanged(Angle course);
    void gpsHeightChanged(Height gpsHeight);
    void mslHeightChanged(Height mslHeight);
    void tasChanged(Speed tas);
    void speedCourseChanged(Speed speed, Angle course);

public slots:
    void setCoord(const Coord &coord);
    void setSpeed(const Speed &speed);
    void setCourse(const Angle &course);
    void setGpsHeight(const Height &gpsHeight);
    void setMslHeight(const Height &mslHeight);
    void setVerticalSpeed(const Speed &verticalSpeed);
    void doTakeoff();
    void doLand();
};

#endif // AIRCRAFT_H
