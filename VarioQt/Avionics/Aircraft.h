#ifndef AIRCRAFT_H
#define AIRCRAFT_H

#include <QObject>

#include "NavigationUtils/Coord.h"
#include "UnitsUtils/Speed.h"
#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Distance.h"
#include "UnitsUtils/Height.h"

class Aircraft : public QObject
{
    Q_OBJECT
public:
    explicit Aircraft(QObject *parent = nullptr);
    Coord coord() const;
    Speed speed() const;
    Degree course() const;
    Height gpsHeight() const;
    Height mslHeight() const;
    Speed tas() const;
    Speed verticalSpeed() const;
    Coord takeoffCoord() const;

private:
    Coord mCoord;
    Coord mTakeoffCoord;
    Speed mSpeed;
    Speed mVerticalSpeed;
    Degree mCourse;
    Height mGpsHeight;
    Height mMslHeight;
signals:
    void coordChanged(Coord coord);
    void speedChanged(Speed speed);
    void verticalSpeedChanged(Speed speed);
    void cmpsChanged(int cmps);
    void courseChanged(Degree course);
    void gpsHeightChanged(Height gpsHeight);
    void mslHeightChanged(Height mslHeight);
    void tasChanged(Speed tas);

public slots:
    void setCoord(const Coord &coord);
    void setSpeed(const Speed &speed);
    void setCourse(const Degree &course);
    void setGpsHeight(const Height &gpsHeight);
    void setMslHeight(const Height &mslHeight);
    void setVerticalSpeed(const Speed &verticalSpeed);
    void doTakeoff();
};

#endif // AIRCRAFT_H
