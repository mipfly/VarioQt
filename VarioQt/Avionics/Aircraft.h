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
    void setCoord(const Coord &coord);

    Speed speed() const;
    void setSpeed(const Speed &speed);

    Degree course() const;
    void setCourse(const Degree &course);

    Height gpsHeight() const;
    void setGpsHeight(const Height &gpsHeight);

    Height mslHeight() const;
    void setMslHeight(const Height &mslHeight);

    Speed tas() const;
    void setTas(const Speed &tas);

private:
    Coord mCoord;
    Speed mSpeed;
    Degree mCourse;
    Height mGpsHeight;
    Height mMslHeight;
    Speed mTas;

signals:
    void coordChanged(Coord coord);
    void speedChanged(Speed speed);
    void courseChanged(Degree course);
    void gpsHeightChanged(Height gpsHeight);
    void mslHeightChanged(Height mslHeight);
    void tasChanged(Speed tas);

public slots:
};

#endif // AIRCRAFT_H
