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

#include "GlideDetails.h"
#include "ui_GlideDetails.h"
#include <QKeyEvent>
#include <QTime>
#include "IGC/IgcParser.h"
#include <QDebug>
#include "Application/ApplicationManager.h"
#include "Hardware/HardwareManager.h"

GlideDetails::GlideDetails(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::GlideDetails)
{
    ui->setupUi(this);

    ui->lblDistance->setValue("Dist km:");
    ui->lblFlightTime->setValue("Flight time:");

    connect(&HardwareManager::instance(),&HardwareManager::gpioPressed,this,&GlideDetails::gpioPressed);
    connect(&HardwareManager::instance(),&HardwareManager::gpioLongPressed,this,&GlideDetails::gpioLongPressed);
}

GlideDetails::~GlideDetails()
{
    delete ui;
}

void GlideDetails::setIgcPath(QString path)
{
    mIgcPath = path;
    ui->flightPlotUi->setIGCPath(path);

    igcParser igcP(path);
    igcP.parse();

    if(igcP.igcLogEntrys.count()<2)return;

    int startTimeSecOfDay = (igcP.igcLogEntrys.first().snapTime).hour() * 3600 +
            (igcP.igcLogEntrys.first().snapTime).minute() * 60 +
            (igcP.igcLogEntrys.first().snapTime).second();
    int endTimeSecOfDay = (igcP.igcLogEntrys.last().snapTime).hour() * 3600 +
            (igcP.igcLogEntrys.last().snapTime).minute() * 60 +
            (igcP.igcLogEntrys.last().snapTime).second();

    int totalFlightTimeSeconds = endTimeSecOfDay - startTimeSecOfDay;

    QTime t(0,0,0,0);
    t = t.addSecs(totalFlightTimeSeconds);

    ui->lblFlightTime->setValue("FTtime:" + t.toString("hh:mm:ss"));

    double flightDistanceKm = (igcP.igcLogEntrys.first().coordonates).distanceSphere(igcP.igcLogEntrys.last().coordonates).toKiloMeters();

    ui->lblDistance->setValue("Dist km: " + QString::number(flightDistanceKm,'f',1));

    qDebug()<<"Total s:"<<totalFlightTimeSeconds;

}

void GlideDetails::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    ApplicationManager::instance().pushNewWidget(this);
}

void GlideDetails::hideEvent(QHideEvent *e)
{
    QWidget::hideEvent(e);
    ApplicationManager::instance().deleteWidget(this);
}

void GlideDetails::gpioLongPressed(int btn)
{
    if(btn == 1)
    {
        hide();
    }
    else
    {
        ui->flightPlotUi->gpioLongPressed(btn);
    }
}

void GlideDetails::gpioPressed(int btn)
{
    ui->flightPlotUi->gpioPressed(btn);
}
