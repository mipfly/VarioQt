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

#ifndef TEXTINPUT_H
#define TEXTINPUT_H

#include <QDialog>

namespace Ui {
class TextInput;
}

class TextInput : public QDialog
{
    Q_OBJECT

public:
    explicit TextInput(QWidget *parent = 0);
    ~TextInput();

    QString value() const;
    void setValue(const QString &value);
    void setCaption(const QString &caption);

    // False when the edit was abandoned (ESC, or back on an empty field). On a
    // cancel the value is restored to what the dialog was opened with, so
    // callers that ignore this still see "nothing changed" rather than a wipe.
    bool accepted() const;

    void setLetters();
    void setNumbers();
    void setMixt();
    void setAllPrintAscii();

private:
    Ui::TextInput *ui;
    void showEvent(QShowEvent *e) Q_DECL_OVERRIDE;
    void hideEvent(QHideEvent *e) Q_DECL_OVERRIDE;

    QString _value;
    QString mValueOnOpen;
    bool mAccepted = false;
    // The button whose hold this dialog started. Repeats are only honoured for
    // that button, so a hold begun while another widget was on top cannot bleed
    // into this one when that widget closes mid-hold.
    int mHoldButton = 0;

    // One step of the ribbon/erase, shared by tap, long press and repeat: a hold
    // is only ever "more of the same tap" on this hardware.
    void step(int btn);
    void acceptAndClose();
    void cancelAndClose();

public slots:
    void gpioPressed(int btn);
    void gpioLongPressed(int btn);
    void gpioRepeatedPressed(int btn);

private slots:
    void letterChoused(QChar letter);
};

#endif // TEXTINPUT_H
