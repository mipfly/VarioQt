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

#include "ChooseInput.h"
#include "ui_ChooseInput.h"

#include "Hardware/HardwareManager.h"
#include "Application/ApplicationManager.h"

ChooseInput::ChooseInput(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::ChooseInput)
{
    ui->setupUi(this);

    connect(&HardwareManager::instance(),&HardwareManager::gpioPressed,this,&ChooseInput::gpioPressed);
    connect(&HardwareManager::instance(),&HardwareManager::gpioLongPressed,this,&ChooseInput::gpioLongPressed);

    ui->msg1->setAlignment(Qt::AlignHCenter);
    ui->msg2->setAlignment(Qt::AlignHCenter);
    ui->msg3->setAlignment(Qt::AlignHCenter);
    ui->valueBox->setValueAlign(Qt::AlignCenter);

    ui->msg1->setSize(14);
    ui->msg2->setSize(14);
    ui->msg3->setSize(14);

    ui->msg1->setNoBorder();
    ui->msg2->setNoBorder();
    ui->msg3->setNoBorder();

    ui->msg1->setStyleSheet("background-color:white;");
    ui->msg2->setStyleSheet("background-color:white;");
    ui->msg3->setStyleSheet("background-color:white;");

    ui->valueBox->setStyleSheet("background-color:white;");
}

ChooseInput::~ChooseInput()
{
    if(isVisible())hide();
    delete ui;
}

void ChooseInput::setValue(QString value)
{
    ui->valueBox->setValue(value);
}

void ChooseInput::setCaption(QString caption)
{
    ui->valueBox->setCaption(caption);
}

void ChooseInput::setChouse1(QString value)
{
    ui->msg1->setValue(value);
    if(value != "")ui->msg1->setAllBorders();
    else ui->msg1->setNoBorder();
}

void ChooseInput::setChouse2(QString value)
{
    ui->msg2->setValue(value);
    if(value != "")ui->msg2->setAllBorders();
    else ui->msg2->setNoBorder();
}

void ChooseInput::setChouse3(QString value)
{
    ui->msg3->setValue(value);
    if(value != "")ui->msg3->setAllBorders();
    else ui->msg3->setNoBorder();
}

void ChooseInput::showEvent(QShowEvent *e)
{
    if(ApplicationManager::instance().landscapeMode())
    {
        resize(300,90);
        move(320/2 - width()/2,240/2 - height()/2);

        /*
        this->ui->msg3->move(220,20 - 10);
        this->ui->msg2->move(220,120 -14 - 10);
        this->ui->msg1->move(220,220 - 20 - 14 -10);
        this->ui->valueBox->move(0,80);
        */
        this->ui->msg3->move(220,0);
        this->ui->msg2->move(220,30);
        this->ui->msg1->move(220,60);
        this->ui->valueBox->move(5,5);

        this->ui->msg3->resize(ui->msg2->width(),ui->msg2->height());
    }
    else
    {
        move(240/2 - width()/2,320/2 - height()/2);
    }
    QWidget::showEvent(e);
    ApplicationManager::instance().pushNewWidget(this);
}

void ChooseInput::hideEvent(QHideEvent *e)
{
    QWidget::hideEvent(e);
    ApplicationManager::instance().deleteWidget(this);
}

void ChooseInput::gpioPressed(int btn)
{
    if(btn == 1 && ui->msg1->getValue()!="")_choice = 1;
    if(btn == 2 && ui->msg2->getValue()!="")_choice = 2;

    if(btn == 3 && ui->msg3->getValue()!="")_choice = 3;
    if(_choice!=-1) close();
}

void ChooseInput::gpioLongPressed(int btn)
{
    if(btn == 1 || btn == 2 || btn ==3)
    {
        _choice = -1;
        close();
    }
}

int ChooseInput::choice() const
{
    return _choice;
}
