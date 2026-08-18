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

#include "TextInput.h"
#include "ui_TextInput.h"
#include "mainui.h"

#include "Hardware/HardwareManager.h"
#include "Application/ApplicationManager.h"
#include "Ui/LetterChooser.h"

TextInput::TextInput(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::TextInput)
{
    ui->setupUi(this);

    connect(&HardwareManager::instance(),&HardwareManager::gpioPressed,this,&TextInput::gpioPressed);
    connect(&HardwareManager::instance(),&HardwareManager::gpioLongPressed,this,&TextInput::gpioLongPressed);
    connect(&HardwareManager::instance(),&HardwareManager::gpioRepeatedPressed,this,&TextInput::gpioRepeatedPressed);
    connect(ui->letterChooser,SIGNAL(select(QChar)),this, SLOT(letterChoused(QChar)));
    connect(ui->letterChooser,&LetterChooser::okChosen,this,&TextInput::acceptAndClose);
    connect(ui->letterChooser,&LetterChooser::cancelChosen,this,&TextInput::cancelAndClose);

    /*
    ui->currentChar->setDrawBorders(false);
    ui->prewChar->setDrawBorders(false);
    ui->nextChar->setDrawBorders(false);

    //ui->currentChar->setNoBorder();
    ui->prewChar->setNoBorder();
    ui->nextChar->setNoBorder();

    ui->currentChar->setAlignment(Qt::AlignHCenter);
    ui->prewChar->setAlignment(Qt::AlignHCenter);
    ui->nextChar->setAlignment(Qt::AlignHCenter);

    ui->currentChar->setValue("A");
    ui->prewChar->setValue("B");
    ui->nextChar->setValue("C");
    */

    ui->textBox->setCaption("Text input");
    ui->textBox->setValueAlign(Qt::AlignLeft);

    move(240/2 - width()/2,320/2 - height()/2);
}

TextInput::~TextInput()
{
    delete ui;
}

QString TextInput::value() const
{
    return _value;
}

void TextInput::setValue(const QString &value)
{
    _value = value;
    ui->textBox->setValue(value);
}

void TextInput::setCaption(const QString &caption)
{
    ui->textBox->setCaption(caption);
}

void TextInput::setLetters()
{
    ui->letterChooser->setLetters();
}

void TextInput::setNumbers()
{
    ui->letterChooser->setNumbers();
}

void TextInput::setMixt()
{
    ui->letterChooser->setMixt();
}

void TextInput::setAllPrintAscii()
{
    ui->letterChooser->setAllPrintAscii();
}

void TextInput::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    ApplicationManager::instance().pushNewWidget(this);

    // Remember what the caller handed us so a cancel can hand it straight back.
    mValueOnOpen = _value;
    mAccepted = false;
    mHoldButton = 0;            // a hold in progress as we open is not ours

    // Editing existing text carries on from its last character rather than
    // making the pilot scroll back from "A" every time.
    if(!_value.isEmpty())
        ui->letterChooser->setStartChar(_value.at(_value.length() - 1));
    if(ApplicationManager::instance().landscapeMode())
    {
        move(400/2 - width()/2,300/2 - height()/2);
    }
    else
    {
        move(300/2 - width()/2,400/2 - height()/2);
    }
}

void TextInput::hideEvent(QHideEvent *e)
{
    QWidget::hideEvent(e);
    ApplicationManager::instance().deleteWidget(this);
}

bool TextInput::accepted() const
{
    return mAccepted;
}

void TextInput::acceptAndClose()
{
    mAccepted = true;
    close();
}

void TextInput::cancelAndClose()
{
    mAccepted = false;
    setValue(mValueOnOpen);     // leave the caller's text exactly as it was
    close();
}

/* One ribbon/erase step. Tap, long press and repeat all land here because the
   hardware cannot separate them: SysGpio only starts emitting gpioRepeatPressed
   after it has emitted gpioLongPressed for the same button, so a hold is always
   a long press followed by repeats. Binding a distinct action to the long press
   would fire it every time somebody holds the button to scroll. */
void TextInput::step(int btn)
{
    if(btn == 1)
    {
        if(_value.isEmpty())
            return;             // repeats must not run on into a cancel
        _value.chop(1);
        setValue(_value);
    }
    if(btn == 2)
    {
        ui->letterChooser->previous();
    }
    if(btn == 3)
    {
        ui->letterChooser->next();
    }
}

void TextInput::gpioPressed(int btn)
{
    if(!ApplicationManager::instance().isActiveWidget(this))return;

    mHoldButton = 0;            // a tap ends any hold we were tracking

    // Back on an empty field means "back": nothing can be lost, since there is
    // nothing left to erase. This is the only cancel that needs no ribbon trip.
    if(btn == 1 && _value.isEmpty())
    {
        cancelAndClose();
        return;
    }

    if(btn == 4)
    {
        ui->letterChooser->choose();
        return;
    }

    step(btn);
}

void TextInput::gpioLongPressed(int btn)
{
    if(!ApplicationManager::instance().isActiveWidget(this))return;

    // Device-only shortcut. Button 4 is the power button and emits no repeats,
    // so this fires once; OK in the ribbon is the route that works everywhere.
    if(btn == 4)
    {
        acceptAndClose();
        return;
    }

    mHoldButton = btn;          // this hold is ours to follow
    step(btn);                  // first step of it
}

void TextInput::gpioRepeatedPressed(int btn)
{
    if(!ApplicationManager::instance().isActiveWidget(this))return;

    // Only continue a hold this dialog itself started. Without this, dismissing
    // a warning with a long press would carry on erasing underneath it.
    if(btn != mHoldButton)return;

    step(btn);                  // subsequent steps of the same hold
}

void TextInput::letterChoused(QChar letter)
{
    _value += letter;
    setValue(_value);
}
