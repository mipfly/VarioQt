#ifndef FANETPLUSMANAGER_H
#define FANETPLUSMANAGER_H

#include <QObject>
#include "NavigationUtils/Coord.h"
#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Height.h"
#include "UnitsUtils/Speed.h"

class FanetPlusCraft
{
public:
    explicit FanetPlusCraft();
    QString flarmId() const;
    void setFlarmId(const QString &flarmId);

    QString name() const;
    void setName(const QString &name);

    Coord coord() const;
    void setCoord(const Coord &coord);

    Speed speed() const;
    void setSpeed(const Speed &speed);

    Speed verticalSpeed() const;
    void setVerticalSpeed(const Speed &verticalSpeed);

    Angle course() const;
    void setCourse(const Angle &course);

    Height gpsHeight() const;
    void setGpsHeight(const Height &gpsHeight);

    Height mslHeight() const;
    void setMslHeight(const Height &mslHeight);

    QTime lastInfo() const;
    void setLastInfo(const QTime &lastInfo);

private:
    Coord mCoord;
    Speed mSpeed;
    Speed mVerticalSpeed;
    Angle mCourse;
    Height mGpsHeight;
    Height mMslHeight;
    QTime mLastInfo;
    QString mFlarmId = "";
    QString mName = "";
};

class FanetPlusManager : public QObject
{
    Q_OBJECT
public:
    static FanetPlusManager & instance()
    {
        static FanetPlusManager instance;
        return instance;
    }
    QList<FanetPlusCraft> trackedCrafts() const;
    void processCraft(const FanetPlusCraft &craft);

private:
    explicit FanetPlusManager(QObject *parent = nullptr);
    virtual ~FanetPlusManager(){}
    int searchAircraftById(QString id);
    QList<FanetPlusCraft> mTrackedCrafts;
};

#endif // FANETPLUSMANAGER_H
