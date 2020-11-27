#include "mainui.h"
#include "ui_mainui.h"

#include <QDebug>
#include <QKeyEvent>

#include "Ui/GndSpeedBox.h"
#include "Ui/Utils/UiElementDescriptor.h"
#include "Avionics/AircraftManager.h"
#include "UnitsUtils/Speed.h"

#include "Hardware/HardwareManager.h"

mainui::mainui(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::mainui)
{
    ui->setupUi(this);

    //**********************TESTS

    mb = new GndSpeedBox(UiElementDescriptor(),this);
    mb->move(10,10);
    mb->setBorder(true);
    mb->setHeight(32);
    mb->setWidth(60);
    mb->setValue("Caca");

    QList<QWidget *> widgetList;
    widgetList.append(mb);

    //foreach (QWidget *w, widgetList) {
    //    w->deleteLater();
    //}

    //**********************TESTS
}

mainui::~mainui()
{
    delete ui;
}

void mainui::speedReceive(Speed sp)
{
    mb->setValue(QString::number(sp.toKilometersPerHour(),'f',0));
}

void mainui::keyPressEvent(QKeyEvent *event)
{
    event->accept();
    HardwareManager::instance().gpioEmulator.keyPressed(event->key());
}
