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

#ifndef LETTERCHOOSER_H
#define LETTERCHOOSER_H

#include <QWidget>
#include <QVector>

namespace Ui {
class LetterChooser;
}

/* The ribbon the text editor scrolls through. Besides the characters it carries
   two action items, ESC and OK, so finishing or abandoning the edit is reachable
   with the same two navigation buttons and a select — never a button-hold.
   Holds only ever repeat their own tap on this device (a repeat is always
   preceded by a long press on the same button), and the remote and the desktop
   emulator produce no repeats at all, so no function may live on a hold alone. */
class LetterChooser : public QWidget
{
    Q_OBJECT

public:
    explicit LetterChooser(QWidget *parent = 0);
    ~LetterChooser();

    void setLetters();
    void setNumbers();
    void setMixt();
    void setAllPrintAscii();
    void reset();

    // Start the ribbon on a given character, so editing existing text carries on
    // from where it left off instead of jumping back to "A".
    void setStartChar(QChar c);

public slots:
    void next();
    void previous();
    void choose();
    void esc();

signals:
    void select(QChar letter);
    void escape();
    void okChosen();
    void cancelChosen();

protected:
    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;

private:
    enum ItemKind { Character, ActionCancel, ActionOk };

    struct Item
    {
        ItemKind kind;
        QChar    ch;
        QString  label;
    };

    Ui::LetterChooser *ui;

    int pos = 0;
    QVector<Item> mItems;

    void setSource(const QString &characters);
    const Item &itemAt(int index) const;
};

#endif // LETTERCHOOSER_H
