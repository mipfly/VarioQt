#ifndef NMEAPARSER_H
#define NMEAPARSER_H

#include <QObject>
#include <QDate>

#include "NavigationUtils/Coord.h"
#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Speed.h"

class NmeaParser : public QObject
{
    Q_OBJECT
public:
    explicit NmeaParser(QObject *parent = nullptr);

private:
    void processRMC(QString msg);

signals:
    void fixCoordonateReceived(Coord coord);
    void fixSpeedReceived(Speed speed);
    void fixCourseReceived(Degree degree);
    void fixDateReceived(QDate date);

public slots:
    void parseMessage(QString msg);
};

#endif // NMEAPARSER_H
