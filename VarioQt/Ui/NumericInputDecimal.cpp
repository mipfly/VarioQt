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

#include "NumericInputDecimal.h"
#include "ui_NumericInputDecimal.h"
#include <math.h>

#include "Hardware/HardwareManager.h"
#include "Application/ApplicationManager.h"

NumericInputDecimal::NumericInputDecimal(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::NumericInputDecimal)
{
    ui->setupUi(this);

    value_ = 0;
    step_ = 1;

    max_ = INT_MAX;
    min_ = INT_MIN;

    ui->valueBox->setValue(QString::number(value_));

    displayDecimals_ = 0;

    connect(&HardwareManager::instance(),&HardwareManager::gpioPressed,this,&NumericInputDecimal::gpioPressed);
    connect(&HardwareManager::instance(),&HardwareManager::gpioLongPressed,this,&NumericInputDecimal::gpioLongPressed);

    move(240/2 - width()/2,320/2 - height()/2);
}

NumericInputDecimal::~NumericInputDecimal()
{
    delete ui;
}

void NumericInputDecimal::showEvent(QShowEvent *e)
{
    if(ApplicationManager::instance().landscapeMode())
    {
        move(320/2 - width()/2,240/2 - height()/2);
    }
    else
    {
        move(240/2 - width()/2,320/2 - height()/2);
    }
    QWidget::showEvent(e);
    ApplicationManager::instance().pushNewWidget(this);
}

void NumericInputDecimal::hideEvent(QHideEvent *e)
{
    QWidget::hideEvent(e);
    ApplicationManager::instance().deleteWidget(this);
}

float NumericInputDecimal::displayDecimals() const
{
    return displayDecimals_;
}

void NumericInputDecimal::setDisplayDecimals(float displayScale)
{
    displayDecimals_ = displayScale;
}

void NumericInputDecimal::setCaption(QString caption)
{
    ui->valueBox->setCaption(caption);
    update();
}




void NumericInputDecimal::gpioPressed(int btn)
{
    if(!ApplicationManager::instance().isActiveWidget(this))return;
    if(btn == ApplicationManager::instance().getUpButton())
    {
        if(value_%10 != 9)
            value_+=step_;
        else
            value_-=9;
        if(value_>max_)value_=max_;
        setValue(value_);
        emit valueChanged(value_);
    }
    if(btn == ApplicationManager::instance().getDownButton())
    {
        if(value_%10 != 0)
            value_ -= step_;
        else value_ += 9;

        setValue(value_);
        emit valueChanged(value_);
    }
    if(btn == 4)
    {
        if(value_ * 10 < max_)
        {
            value_*=10;
            setValue(value_);
            emit valueChanged(value_);
        }
        else
        {
            close();
        }
    }
}

void NumericInputDecimal::gpioLongPressed(int btn)
{
    if(!ApplicationManager::instance().isActiveWidget(this))return;
    if(btn == 4)
    {
        value_ /= 10;
        setValue(value_);
        emit valueChanged(value_);
    }
    if(btn == 1)
    {
        close();
    }
}

int NumericInputDecimal::max() const
{
    return max_;
}

void NumericInputDecimal::setMax(int max)
{
    max_ = max;
}

int NumericInputDecimal::value() const
{
    return value_;
}

void NumericInputDecimal::setValue(int value)
{
    value_ = value;
    ui->valueBox->setValue(QString::number((float)value_/(pow(10,displayDecimals_)),'f',displayDecimals_));
    repaint();
}
