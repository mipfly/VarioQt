/*
VarioQt
Copyright (C) 2019  SC TechSwarm SRL

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "Coord.h"

#include <cmath>

#include <QString>
#include <QDataStream>
#include "Application/VarioQSettings.h"

#include "Geo.h"
#include "UnitsUtils/Distance.h"
#include "UnitsUtils/UnitManager.h"

#define d2r (M_PI / 180.0)
#define r2d (180.0 / M_PI)

CoordDistanceMethod Coord::s_distanceMethod = CoordDistanceMethod::None;

/* The FAI sphere: 6371.0 km is the radius the Sporting Code, GAP scoring and
   XCTrack all use. It was 6367 here, which made every "FAI sphere" distance
   0.063 % short — 74 m on a 117 km task, enough to disagree with the phone. */
static const double FaiSphereRadiusKm = 6371.0;

//calculate haversine distance for linear distance
double haversineMeters(const double lat1,const double long1,const double lat2,const double long2)
{
    double dlong = (long2 - long1) * d2r;
    double dlat = (lat2 - lat1) * d2r;
    double a = pow(sin(dlat/2.0), 2) + cos(lat1*d2r) * cos(lat2*d2r) * pow(sin(dlong/2.0), 2);
    double c = 2 * atan2(sqrt(a), sqrt(1-a));
    double d = FaiSphereRadiusKm * c;

    return d*1000;
}

double vincentyMeters(double lat1, double long1, double lat2, double long2)
{
    float a = 6378137,
            b = 6356752.3142,
            f = 1 / 298.257223563, // WGS-84 ellipsoid params
            L = (long2-long1) * d2r,
            U1 = atan((1 - f) * tan(lat1 * d2r)),
            U2 = atan((1 - f) * tan(lat2 * d2r)),
            sinU1 = sin(U1),
            cosU1 = cos(U1),
            sinU2 = sin(U2),
            cosU2 = cos(U2),
            lambda = L,
            lambdaP,
            iterLimit = 10;
    float cosSigma,
            sigma ,
            sinAlpha ,
            cosSqAlpha,
            cos2SigmaM,
            C,sinLambda,cosLambda,sinSigma;

    do {
        sinLambda = sin(lambda);
        cosLambda = cos(lambda);
        sinSigma = sqrt((cosU2 * sinLambda) * (cosU2 * sinLambda) + (cosU1 * sinU2 - sinU1 * cosU2 * cosLambda) * (cosU1 * sinU2 - sinU1 * cosU2 * cosLambda));
        if (0 == sinSigma) {
            return 0; // co-incident points
        };
        cosSigma = sinU1 * sinU2 + cosU1 * cosU2 * cosLambda;
        sigma = atan2(sinSigma, cosSigma);
        sinAlpha = cosU1 * cosU2 * sinLambda / sinSigma;
        cosSqAlpha = 1 - sinAlpha * sinAlpha;
        cos2SigmaM = cosSigma - 2 * sinU1 * sinU2 / cosSqAlpha;
        C = f / 16 * cosSqAlpha * (4 + f * (4 - 3 * cosSqAlpha));
        lambdaP = lambda;
        lambda = L + (1 - C) * f * sinAlpha * (sigma + C * sinSigma * (cos2SigmaM + C * cosSigma * (-1 + 2 * cos2SigmaM * cos2SigmaM)));
    } while (fabsf(lambda - lambdaP) > 1e-12 && --iterLimit > 0);

    float uSq = cosSqAlpha * (a * a - b * b) / (b * b);
    float A = 1 + uSq / 16384.0 * (4096 + uSq * (-768 + uSq * (320 - 175 * uSq)));
    float B = uSq / 1024.0 * (256 + uSq * (-128 + uSq * (74 - 47 * uSq)));
    float deltaSigma = B * sinSigma * (cos2SigmaM + B / 4.0 * (cosSigma * (-1 + 2 * cos2SigmaM * cos2SigmaM) - B / 6.0 * cos2SigmaM * (-3 + 4 * sinSigma * sinSigma) * (-3 + 4 * cos2SigmaM * cos2SigmaM)));
    float s = b * A * (sigma - deltaSigma);

    return s;
}

Distance Coord::distanceSphere(const Coord &to) const
{
    return Distance::fromMeters(haversineMeters(mLat.toDouble(),mLon.toDouble(),to.mLat.toDouble(),to.mLon.toDouble()));
}

Distance Coord::distanceWGS84(const Coord &to) const
{
    return Distance::fromMeters(vincentyMeters(mLat.toDouble(),mLon.toDouble(),to.mLat.toDouble(),to.mLon.toDouble()));
}

Distance Coord::distanceAuto(const Coord &to) const
{
    if(globalDistanceMethod()==CoordDistanceMethod::WGS84)
    {
        return distanceWGS84(to);
    }
    else
    {
        return distanceSphere(to);
    }
}

double Coord::distanceMLat(const Coord &to)
{
    double ret = haversineMeters(mLat.toDouble(),mLon.toDouble(),to.mLat.toDouble(),mLon.toDouble());
    if(mLat.toDouble() > to.mLat.toDouble())return -ret;
    else return ret;
}

double Coord::distanceMLon(const Coord &to)
{
    double ret = haversineMeters(mLat.toDouble(),mLon.toDouble(),mLat.toDouble(),to.mLon.toDouble());
    if(mLon.toDouble() > to.mLon.toDouble())return -ret;
    else return ret;
}

double Coord::bearingTo(const Coord &to) const
{
    double dy = to.mLat.toDouble() - this->mLat.toDouble();
    double dx = cosf(M_PI/180*this->mLat.toDouble())*(to.mLon.toDouble() - this->mLon.toDouble());
    double angle = atan2f(dx, dy);
    return angle;
}

void Coord::translateTo(double distancem, double bearing)
{
    //get distance on x and y
    double distanceX = distancem * cos(bearing);
    double distanceY = distancem * sin(bearing);

    double latDifference = distanceX / 111045;

    double _1DegreOfLongitude = cos(mLat.toDouble() * M_PI / 180) * 111045;

    double lonDifference = distanceY / _1DegreOfLongitude;

    mLat = mLat.toDouble() + latDifference;
    mLon = mLon.toDouble() + lonDifference;
}

void Coord::translateToWGS84(double distancem, double bearing)
{
    float a = 6378137,  f = 1.0/298.257223563;  // WGS-84 ellipsiod
    float b = (1-f)*a;;
    float s = distancem;
    float alpha1 = bearing;
    float sinAlpha1 = sin(alpha1);
    float cosAlpha1 = cos(alpha1);

    float tanU1 = (1-f) * tan(d2r * mLat.toDouble());
    float cosU1 = 1 / sqrt((1 + tanU1*tanU1)), sinU1 = tanU1*cosU1;
    float sigma1 = atan2(tanU1, cosAlpha1);
    float sinAlpha = cosU1 * sinAlpha1;
    float cosSqAlpha = 1 - sinAlpha*sinAlpha;
    float uSq = cosSqAlpha * (a*a - b*b) / (b*b);
    float A = 1 + uSq/16384*(4096+uSq*(-768+uSq*(320-175*uSq)));
    float B = uSq/1024 * (256+uSq*(-128+uSq*(74-47*uSq)));
    float sinSigma,cosSigma,cos2SigmaM;

    float sigma = s / (b*A), sigmaP = 2*M_PI;
    int iterLimmit = 10;
    do{
        cos2SigmaM = cos(2*sigma1 + sigma);
        sinSigma = sin(sigma);
        cosSigma = cos(sigma);
        float deltaSigma = B*sinSigma*(cos2SigmaM+B/4*(cosSigma*(-1+2*cos2SigmaM*cos2SigmaM)-
                                                       B/6*cos2SigmaM*(-3+4*sinSigma*sinSigma)*(-3+4*cos2SigmaM*cos2SigmaM)));
        sigmaP = sigma;
        sigma = s / (b*A) + deltaSigma;
    }while(fabsf(sigma-sigmaP) > 1e-12 && --iterLimmit>0);

    float tmp = sinU1*sinSigma - cosU1*cosSigma*cosAlpha1;
    float lat2 = atan2(sinU1*cosSigma + cosU1*sinSigma*cosAlpha1,
                       (1-f)*sqrt(sinAlpha*sinAlpha + tmp*tmp));
    float lambda = atan2(sinSigma*sinAlpha1, cosU1*cosSigma - sinU1*sinSigma*cosAlpha1);
    float C = f/16*cosSqAlpha*(4+f*(4-3*cosSqAlpha));
    float L = lambda - (1-C) * f * sinAlpha *
            (sigma + C*sinSigma*(cos2SigmaM+C*cosSigma*(-1+2*cos2SigmaM*cos2SigmaM)));

    //float revAz = atan2(sinAlpha, -tmp);  // final bearing

    mLat = lat2 * r2d;
    mLon = mLon.toDouble() + L * r2d;
}

void Coord::translateToAuto(double distancem, double bearing)
{
    if(globalDistanceMethod()==CoordDistanceMethod::WGS84)
    {
        translateToWGS84(distancem,bearing);
    }
    else
    {
        translateTo(distancem,bearing);
    }
}

void Coord::setLat(double lat)
{
    mLat = lat;
    mLatSet = true;
}

void Coord::setLon(double lon)
{
    mLon = lon;
    mLonSet = true;
}

Latitude Coord::getLat() const
{
    return mLat;
}
Longitude Coord::getLon() const
{
    return mLon;
}

QString Coord::getLatStr()
{

    SystemCoord::CoordInputFormat format = SystemCoord::prefferedUnit();

    QString valueStr;

    double _lat = mLat.toDouble();
    if(_lat >=0)valueStr += "N";
    else valueStr += "S";
    if(format == SystemCoord::Decimal)
    {
        valueStr += QString("%1").arg(fabs(_lat),8,'f',4,'0');
        valueStr[1]=' ';
        return valueStr;
    }
    if(format == SystemCoord::DMS)
    {
        valueStr += QString::number(Coord::getDegrees(_lat)).rightJustified(3,'0');
        valueStr += "°";
        valueStr += QString::number(Coord::getMinutes(_lat)).rightJustified(2,'0');
        valueStr += "'";
        valueStr += QString::number(Coord::getSeconds(_lat)).rightJustified(2,'0');
        valueStr += "\"";
        valueStr[1]=' ';
        return valueStr;
    }
    return QString();
}

QString Coord::getLonStr()
{
    SystemCoord::CoordInputFormat format = SystemCoord::prefferedUnit();

    QString valueStr;
    double _lon = mLon.toDouble();
    if(_lon >=0)valueStr += "E";
    else valueStr += "W";

    if(format == SystemCoord::Decimal)
    {
        valueStr += QString("%1").arg(fabs(_lon),8,'f',4,'0');
        return valueStr;
    }
    if(format == SystemCoord::CoordInputFormat::DMS)
    {
        valueStr += QString::number(Coord::getDegrees(_lon)).rightJustified(3,'0');
        valueStr += "°";
        valueStr += QString::number(Coord::getMinutes(_lon)).rightJustified(2,'0');
        valueStr += "'";
        valueStr += QString::number(Coord::getSeconds(_lon)).rightJustified(2,'0');
        valueStr += "\"";
        return valueStr;
    }
    return QString();
}

bool Coord::isValid() const
{
    return mLatSet & mLonSet;
}

int Coord::getDegrees(double coordonate)
{
    coordonate = fabs(coordonate);
    double degrees;
    modf(coordonate,&degrees);
    return (int)degrees;
}

int Coord::getMinutes(double coordonate)
{
    coordonate = fabs(coordonate);
    double degrees;
    modf(coordonate,&degrees);
    double minutes;
    modf((coordonate-degrees)*60, &minutes);
    return (int)minutes;
}

int Coord::getSeconds(double coordonate)
{
    coordonate = fabs(coordonate);
    double degrees;
    modf(coordonate,&degrees);
    double minutes;
    modf((coordonate-degrees)*60, &minutes);
    float seconds = ((float)coordonate - (float)degrees - ((float)minutes)/60) * 3600;
    return (int)seconds;
}

double Coord::getCoord(int degrees, int minutes, int seconds)
{
    return (double)degrees + (double)minutes/60 + (double)seconds/3600;
}

QTime Coord::snaptime() const
{
    return mSnaptime;
}

bool Coord::hasSnaptime() const
{
    return mSnaptime.isValid();
}

void Coord::setSnaptime(QTime snaptime)
{
    mSnaptime = snaptime;
}

int Coord::gpsHeight() const
{
    return mGpsHeight;
}

bool Coord::hasGpsHeight() const
{
    return mGpsHeightSet;
}

void Coord::setGpsHeight(int gpsHeight)
{
    mGpsHeight = gpsHeight;
    mGpsHeightSet = true;
}

void Coord::clearMetadata()
{
    mGpsHeight = 0;
    mGpsHeightSet = false;
    mSnaptime = QTime();
}

void Coord::setGlobalDistanceMethod(CoordDistanceMethod dm)
{
    s_distanceMethod = dm;
    VarioQSettings settings;
    settings.setValue("distanceMethod",(int)s_distanceMethod);
}

CoordDistanceMethod Coord::globalDistanceMethod()
{
    if(s_distanceMethod == CoordDistanceMethod::None)
    {
        VarioQSettings settings;
        s_distanceMethod=static_cast<CoordDistanceMethod>(settings.value("distanceMethod",0).toInt());
        return s_distanceMethod;
    }
    return s_distanceMethod;
}

Coord::Coord()
{
}


Coord::Coord(const Latitude &lat, const Longitude &lon)
    : mLat(lat.toDouble()), mLon(lon.toDouble())
{
    mLatSet = true;
    mLonSet = true;
}

Coord::~Coord()
{
}

QDataStream &operator<<(QDataStream &out, const Coord &coord)
{
    out << coord.getLat().toDouble() << coord.getLon().toDouble();
    return out;
}

QDataStream &operator>>(QDataStream &in, Coord &coord)
{
    coord.clearMetadata();
    double lat,lon;
    in >> lat >> lon;
    coord.setLat(lat);
    coord.setLon(lon);
    return in;
}
