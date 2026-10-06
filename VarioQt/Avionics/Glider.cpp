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

#include "Glider.h"
#include "Application/VarioQSettings.h"
#include <QDebug>
#include <QFile>

Glider::Glider(QObject *parent) : QObject(parent)
{
    VarioQSettings settings;
    Vario::GliderDefinitionStruct tmpGlider;

    /* Load the default glider and values */
    tmpGlider.name = "DEFAULT";
    tmpGlider.trimSpeed = settings.value("Glider/trimSpeed",40).toFloat();
    tmpGlider.description = "Default glider";
    tmpGlider.polar = false;

     _gliders.append(tmpGlider);

    /*Load glider definitions from file*/
    if (loadGliders(QString("./resources/gliders.txt")) == false) {
        setActiveGliderByName("DEFAULT");
    } else {
        if (setActiveGliderByName(settings.value("Glider/activeGlider","DEFAULT").toString()) == false) {
            setActiveGliderByName("DEFAULT");
        }
    }
}

/* Kept apart from the destructor so it can also be asked for. These values live
   in memory while the instrument runs and only reach the settings file on the
   way out, which is fine for a device that is switched off but not for one that
   can be killed -- a simulator session ends by being killed, and everything the
   pilot had set would go with it. */
void Glider::saveSettings()
{
    VarioQSettings settings;
    settings.setValue("Glider/activeGlider", _activeGlider.name);
    settings.setValue("Glider/trimSpeed", _activeGlider.trimSpeed);
}

Glider::~Glider()
{
    saveSettings();
}

int Glider::getNumGliderDefined() {
    return _gliders.count();
}

bool Glider::isPolarActive() {
    return _activeGlider.polar;
}

bool Glider::setActiveGliderByName(QString name) {
    for (int index=0; index<_gliders.count(); index++) {
        if (_gliders.at(index).name == name) {
            _activeGlider = _gliders.at(index);

            qDebug() << "Set glider to : " + _activeGlider.name;

            return true;
        }
    }

    return false;
}

QString Glider::getGliderName(int listIndex) {

    Vario::GliderDefinitionStruct tmpGlider;

    tmpGlider = _gliders.at(listIndex);

    return tmpGlider.name;
}

QString Glider::getGliderDescription(int listIndex) {

    QString description;

    Vario::GliderDefinitionStruct tmpGlider;

    tmpGlider = _gliders.at(listIndex);


    description =   tmpGlider.description + "\n";
    description +=  "Trim speed :"+QString::number(tmpGlider.trimSpeed) + "\n";

    if (tmpGlider.polar == false) {
        description += "Polar not active\n";
    } else {
        description += "Min sink :" + QString::number(tmpGlider.minSinkMs) + "m/s@" + QString::number(tmpGlider.minSinkSpeedKmh)+"km/h\n";
        description += "Mid sink :" + QString::number(tmpGlider.midSinkMs) + "m/s@" + QString::number(tmpGlider.midSinkSpeedKmh)+"km/h\n";
        description += "Max sink :" + QString::number(tmpGlider.highSinkMs) + "m/s@" + QString::number(tmpGlider.highSinkSpeedKmh)+"km/h\n";
    }

    return description;

}

void Glider::selectGlider(int listIndex) {
    _activeGlider = _gliders.at(listIndex);
    qDebug() << "Glider set to " + _activeGlider.name;
}

QString Glider::getActiveGliderName() {
    return _activeGlider.name;
}

bool Glider::loadGliders(QString fileName) {

    bool result;
    bool error = false;

    qDebug() << "loadGliders("+fileName+")";

    QFile file(fileName);

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qDebug() << "File open error:" << file.errorString();
        return false;
    }

    while ((!file.atEnd())&&(!error)) {

        QByteArray line = file.readLine();
        QList<QByteArray> list = line.split(';');

        if (list.size() < 10) {
            qDebug() << "Line contains to few fields to be parsed into a glider definition";
        } else {

            Vario::GliderDefinitionStruct tmpGlider;

            tmpGlider.name = list.at(0).trimmed();
            tmpGlider.polar = (bool)list.at(1).trimmed().toInt(&result);
            tmpGlider.minSinkSpeedKmh = list.at(2).trimmed().toFloat(&result);
            tmpGlider.minSinkMs = list.at(3).trimmed().toFloat(&result);
            tmpGlider.midSinkSpeedKmh = list.at(4).trimmed().toFloat(&result);
            tmpGlider.midSinkMs = list.at(5).trimmed().toFloat(&result);
            tmpGlider.highSinkSpeedKmh = list.at(6).trimmed().toFloat(&result);
            tmpGlider.highSinkMs = list.at(7).trimmed().toFloat(&result);
            tmpGlider.trimSpeed = list.at(8).trimmed().toFloat(&result);
            tmpGlider.description = list.at(9).trimmed();

            _gliders.append(tmpGlider);

            qDebug() << "Loaded : (" << _gliders.size() << "):" << tmpGlider.name << " " << tmpGlider.description;


        }
    }

    return true;

}

void Glider::setHeight(int hgt)
{
    height = hgt;
}

void Glider::setHeading(qreal hdg)
{
    heading = hdg;
}

void Glider::setGroundSpeed(qreal gndSpeed)
{
    groundSpeed = gndSpeed;
}

void Glider::setPosition(Coord pos)
{
    position = pos;
}

void Glider::setTrimSpeed(float value)
{
    _activeGlider.trimSpeed = value;
}

Coord Glider::getPosition() const
{
    return position;
}

float Glider::getGroundSpeed() const
{
    return groundSpeed;
}

float Glider::getHeading() const
{
    return heading;
}

int Glider::getHeight() const
{
    return height;
}

float Glider::getTrimSpeed() const
{
    return _activeGlider.trimSpeed;
}


double Glider::getMinSinkSpeedKmh()
{
    return _activeGlider.minSinkSpeedKmh;
}

double Glider::getMinSinkMs()
{
    return _activeGlider.minSinkMs;
}

double Glider::getMidSinkSpeedKmh()
{
    return _activeGlider.midSinkSpeedKmh;
}

double Glider::getMidSinkMs()
{
    return _activeGlider.midSinkMs;
}

double Glider::getHighSinkSpeedKmh()
{
    return _activeGlider.highSinkSpeedKmh;
}

double Glider::getHighSinkMs()
{
    return _activeGlider.highSinkMs;
}


