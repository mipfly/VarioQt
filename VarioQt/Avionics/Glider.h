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

#ifndef GLIDER_H
#define GLIDER_H

#include <QObject>
#include "NavigationUtils/Coord.h"
#include "NavigationUtils/SpeedToFly.h"

namespace Vario
{
    struct GliderDefinitionStruct {
        QString name;
        float   trimSpeed;
        QString description;
        bool    polar;
        double minSinkSpeedKmh;
		double minSinkMs;
		double midSinkSpeedKmh;
		double midSinkMs;
		double highSinkSpeedKmh;
		double highSinkMs;
    };
}


class Glider : public QObject
{
    Q_OBJECT
public:
    explicit Glider(QObject *parent = nullptr);
    ~Glider();

    float getTrimSpeed() const;
    void setTrimSpeed(float value);
    void saveSettings();

    int getHeight() const;

    float getHeading() const;

    float getGroundSpeed() const;

    Coord getPosition() const;
    bool loadGliders(QString fileName);
    void selectGlider(int listIndex);
    QString getGliderName(int listIndex);
    QString getActiveGliderName();
    QString getGliderDescription(int listIndex);
    int getNumGliderDefined();
    bool setActiveGliderByName(QString name);
    bool isPolarActive();
    double getMinSinkSpeedKmh();
	double getMinSinkMs();
	double getMidSinkSpeedKmh();
	double getMidSinkMs();
	double getHighSinkSpeedKmh();
	double getHighSinkMs();

signals:

public slots:
    void setHeight(int hgt);
    void setHeading(qreal hdg);
    void setGroundSpeed(qreal gndSpeed);
    void setPosition(Coord pos);

private:
    //float glide = 9;
    //float trimSpeed = 40;
    int height;
    float heading;
    float groundSpeed = 0;
    Coord position;
    QList<Vario::GliderDefinitionStruct> _gliders;
    Vario::GliderDefinitionStruct _activeGlider;

};

#endif // GLIDER_H
