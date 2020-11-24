#include "mainui.h"
#include "ui_mainui.h"

#include "Ui/MagicBox.h"
#include "Avionics/AircraftManager.h"

mainui::mainui(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::mainui)
{
    ui->setupUi(this);


    //**********************TESTS

    mb = new MagicBox(this);
    mb->move(10,10);
    mb->setBorder(true);
    mb->setHeight(32);
    mb->setWidth(60);
    mb->setValue("Caca");
    mb->setCaption("Maca");

    QList<QWidget *> widgetList;
    widgetList.append(mb);

    connect(&AircraftManager::instance().aircraft,
            &Aircraft::speedChanged,
            this,
            &mainui::speedReceive);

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
