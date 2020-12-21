#include "NmeaParser.h"

#include <QStringList>
#include <QTime>
#include <QDebug>

#include "NavigationUtils/Coord.h"

#include "UnitsUtils/Speed.h"
#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Height.h"

NmeaParser::NmeaParser(QObject *parent) : QObject(parent)
{

}

void NmeaParser::processRMC(QString msg)
{
    QStringList tokens = msg.split(",");
    Coord fixCoord;
    Speed fixSpeed;
    Angle fixCourse;

    bool fixValid = false;
    if(tokens.at(1)!="")
    {
        QTime snapTime = QTime::fromString(tokens.at(1),"HHmmss.z");
        fixCoord.setSnaptime(snapTime);
    }
    if(tokens.at(2)!="")
    {
        if(tokens.at(2)=="A")fixValid = true;
        else return;
    }
    if(tokens.at(3)!="")
    {
        fixCoord.setLat(Latitude::fromNmeaString(tokens.at(3),tokens.at(4)));
    }
    if(tokens.at(5)!="")
    {
        fixCoord.setLon(Longitude::fromNmeaString(tokens.at(5),tokens.at(6)));
    }
    if(tokens.at(7)!="")
    {
        fixSpeed = Speed::fromKnots(tokens.at(7).toFloat());
    }
    if(tokens.at(8)!="")
    {
        fixCourse = Angle::fromDegrees(tokens.at(8).toFloat());
    }
    if(tokens.at(9)!="")
    {
        emit fixDateStrReceived(tokens.at(9));
    }
    if(tokens.at(1)!="")
    {
        emit fixTimeStrReceived(tokens.at(1));
    }

    if(fixValid)
    {
        emit fixCoordonateReceived(fixCoord);
        emit fixCourseReceived(fixCourse);
        emit fixSpeedReceived(fixSpeed);
        emit fixSpeedCourseReceived(fixSpeed,fixCourse);
    }
}

void NmeaParser::processGVAR(QString msg)
{
    //$GVAR,verticalSpeed,MSLHeight,temperature,dinamicPressure
    //[1]verticalSpeed in cm/sec
    //[2]MSLHeight in meters
    //[3]temperature interiour in C degrees
    //[4]differentialPressure in mBars*100
    //[5]instant tas
    //[6]pitch*100
    //[7]roll*100
    //[8]magnetom_x
    //[9]magnetom_y
    //[10]magnetom_z
    QStringList tokens = msg.split(",");
    Height height;
    Speed verticalSpeed;

    if(tokens.at(1)!="")
    {
        verticalSpeed = Speed(tokens.at(1).toFloat()/100);
    }
    if(tokens.at(2)!="")
    {
        height = Height::fromMeters(tokens.at(2).toInt());
    }

    emit varioVerticalSpeedChanged(verticalSpeed);
    emit varioMslHeightChanged(height);
}

void NmeaParser::processGGA(QString msg)
{
    QStringList tokens = msg.split(",");
    Height height;
    if(tokens.at(9)!="")
    {
        float heightMeters = tokens.at(9).toFloat();
        height = Height::fromMeters(heightMeters);
    }

    emit fixHeightReceived(height);
}

void NmeaParser::parseMessage(QString msg)
{
    if(msg.startsWith("$GNRMC"))
    {
        processRMC(msg);
    }
    if(msg.startsWith("$GNGGA"))
    {
        processGGA(msg);
    }
    if(msg.startsWith("$GVAR"))
    {
        processGVAR(msg);
    }
}
