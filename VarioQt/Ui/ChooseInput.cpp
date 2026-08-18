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
#include "GlobalDefines.h"

ChooseInput::ChooseInput(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::ChooseInput)
{
    ui->setupUi(this);

    // ChooseInput itself is the invisible event-loop controller.
    setWindowFlags(Qt::FramelessWindowHint | Qt::Dialog);
    resize(1, 1);

    // --- Info panel: shows the caption + value message ---
    mInfoPanel = new QWidget(nullptr, Qt::FramelessWindowHint);
    mInfoPanel->setStyleSheet("background-color:white; border:1px solid black;");

    ui->valueBox->setParent(mInfoPanel);
    ui->valueBox->setStyleSheet("background-color:white;");
    ui->valueBox->setValueAlign(Qt::AlignCenter);

    // --- Choices panel: shows the three choice buttons ---
    mChoicesPanel = new QWidget(nullptr, Qt::FramelessWindowHint);

    ui->msg1->setParent(mChoicesPanel);
    ui->msg2->setParent(mChoicesPanel);
    ui->msg3->setParent(mChoicesPanel);

    ui->msg1->setAlignment(Qt::AlignHCenter);
    ui->msg2->setAlignment(Qt::AlignHCenter);
    ui->msg3->setAlignment(Qt::AlignHCenter);

    ui->msg1->setSize(14);
    ui->msg2->setSize(14);
    ui->msg3->setSize(14);

    ui->msg1->setNoBorder();
    ui->msg2->setNoBorder();
    ui->msg3->setNoBorder();

    ui->msg1->setStyleSheet("background-color:white;");
    ui->msg2->setStyleSheet("background-color:white;");
    ui->msg3->setStyleSheet("background-color:white;");

    connect(&HardwareManager::instance(), &HardwareManager::gpioPressed,
            this, &ChooseInput::gpioPressed);
    connect(&HardwareManager::instance(), &HardwareManager::gpioLongPressed,
            this, &ChooseInput::gpioLongPressed);
}

ChooseInput::~ChooseInput()
{
    if(isVisible()) hide();
    delete mInfoPanel;     // also deletes valueBox (Qt parent-child ownership)
    delete mChoicesPanel;  // also deletes msg1/2/3
    delete ui;             // frees the Ui struct only; no widget pointers deleted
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
    if(value != "") ui->msg1->setAllBorders();
    else            ui->msg1->setNoBorder();
}

void ChooseInput::setChouse2(QString value)
{
    ui->msg2->setValue(value);
    if(value != "") ui->msg2->setAllBorders();
    else            ui->msg2->setNoBorder();
}

void ChooseInput::setChouse3(QString value)
{
    ui->msg3->setValue(value);
    if(value != "") ui->msg3->setAllBorders();
    else            ui->msg3->setNoBorder();
}

void ChooseInput::showEvent(QShowEvent *e)
{
    // Keep the controller dialog off-screen — only the two panels are visible.
    move(-10, -10);

    if(ApplicationManager::instance().landscapeMode())
    {
        // Landscape (LCD_HEIGHT × LCD_WIDTH = 400×300).
        // Info panel: left-centre of the screen.
        // Choices: right edge, covering only the 3 choice-button rows (y=75..300).
        const int rowH = LCD_WIDTH / 4;             // 75 px per button slot
        const int btnW = 80;

        const int infW = 200, infH = 50;
        mInfoPanel->resize(infW + 2, infH + 2);     // +2 for 1 px border each side
        mInfoPanel->move(10, (LCD_WIDTH - infH) / 2);
        ui->valueBox->resize(infW, infH);
        ui->valueBox->move(1, 1);

        mChoicesPanel->resize(btnW, rowH * 3);      // 240 px tall
        mChoicesPanel->move(LCD_HEIGHT - btnW, rowH);  // flush right, starts at button 3
        ui->msg3->resize(btnW, rowH);
        ui->msg2->resize(btnW, rowH);
        ui->msg1->resize(btnW, rowH);
        ui->msg3->move(0, rowH * 0);                // screen y = 75  → button 3
        ui->msg2->move(0, rowH * 1);                // screen y = 150 → button 2
        ui->msg1->move(0, rowH * 2);                // screen y = 225 → button 1
    }
    else
    {
        // Portrait (LCD_WIDTH × LCD_HEIGHT = 300×400).
        // Info panel: left-aligned, vertically centred.
        // Choices: compact horizontal strip just below the info panel.
        const int infW    = LCD_WIDTH * 3 / 4;      // 225 px
        const int infH    = 50;
        const int choiceH = 30;
        const int gap     = 4;
        const int totalH  = infH + gap + choiceH;
        const int topY    = (LCD_HEIGHT - totalH) / 2;

        mInfoPanel->resize(infW + 2, infH + 2);
        mInfoPanel->move(0, topY);
        ui->valueBox->resize(infW, infH);
        ui->valueBox->move(1, 1);

        const int choiceW = infW / 3;               // 75 px each
        mChoicesPanel->resize(infW, choiceH);
        mChoicesPanel->move(0, topY + infH + 2 + gap);
        ui->msg1->resize(choiceW, choiceH);
        ui->msg2->resize(choiceW, choiceH);
        ui->msg3->resize(choiceW, choiceH);
        ui->msg1->move(0,             0);
        ui->msg2->move(choiceW,       0);
        ui->msg3->move(choiceW * 2,   0);
    }

    mInfoPanel->show();
    mChoicesPanel->show();

    QWidget::showEvent(e);
    ApplicationManager::instance().pushNewWidget(this);
}

void ChooseInput::hideEvent(QHideEvent *e)
{
    mInfoPanel->hide();
    mChoicesPanel->hide();
    QWidget::hideEvent(e);
    ApplicationManager::instance().deleteWidget(this);
}

void ChooseInput::gpioPressed(int btn)
{
    if(!ApplicationManager::instance().isActiveWidget(this))return;
    if(btn == 1 && ui->msg1->getValue() != "") _choice = 1;
    if(btn == 2 && ui->msg2->getValue() != "") _choice = 2;
    if(btn == 3 && ui->msg3->getValue() != "") _choice = 3;
    if(_choice != -1) close();
}

void ChooseInput::gpioLongPressed(int btn)
{
    if(!ApplicationManager::instance().isActiveWidget(this))return;
    if(btn == 1 || btn == 2 || btn == 3)
    {
        _choice = -1;
        close();
    }
}

int ChooseInput::choice() const
{
    return _choice;
}
