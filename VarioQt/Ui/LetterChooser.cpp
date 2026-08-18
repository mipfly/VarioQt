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

#include "LetterChooser.h"
#include "ui_LetterChooser.h"

#include <QtDebug>
#include <QKeyEvent>
#include <QPainter>

#include "Ui/Utils/PixelStr.h"

static const QString UPPERCASE ("ABCDEFGHIJKLMNOPQRSTUVWXYZ ");
static const QString NUMBERS ("-.0123456789");

static const QString MIXT ("ABCDEFGHIJKLMNOPQRSTUVWXYZ -.0123456789");

static const QString ALLPRINTASCII ("!\"#$%&\'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~");

LetterChooser::LetterChooser(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::LetterChooser)
{
    ui->setupUi(this);

    setSource(UPPERCASE);
}

LetterChooser::~LetterChooser()
{
    if(isVisible())hide();
    delete ui;
}

/* Characters first, then ESC, then OK. The order matters: stepping back from the
   first character wraps onto the last item, so the benign action (OK, which only
   closes and keeps what was typed) sits at that spot rather than the one that
   throws the edit away. */
void LetterChooser::setSource(const QString &characters)
{
    mItems.clear();
    mItems.reserve(characters.length() + 2);

    for(const QChar &c : characters)
        mItems.append({Character, c, QString(c)});

    mItems.append({ActionCancel, QChar(), QStringLiteral("ESC")});
    mItems.append({ActionOk,     QChar(), QStringLiteral("OK")});

    if(pos >= mItems.count())
        pos = 0;

    update();
}

const LetterChooser::Item &LetterChooser::itemAt(int index) const
{
    return mItems.at((index % mItems.count() + mItems.count()) % mItems.count());
}

void LetterChooser::setLetters() {
    setSource(UPPERCASE);
}

void LetterChooser::setNumbers() {
    setSource(NUMBERS);
}

void LetterChooser::setMixt() {
    setSource(MIXT);
}

void LetterChooser::setAllPrintAscii() {
    setSource(ALLPRINTASCII);
}

void LetterChooser::reset() {
    pos = 0;
    update();
}

void LetterChooser::setStartChar(QChar c)
{
    for(int i = 0; i < mItems.count(); i++)
    {
        if(mItems.at(i).kind == Character && mItems.at(i).ch == c)
        {
            pos = i;
            update();
            return;
        }
    }
}

void LetterChooser::next()  {
    if(mItems.isEmpty())return;
    pos++;
    if (pos >= mItems.count()) {
        pos = 0;
    }
    update();
}

void LetterChooser::previous()  {
    if(mItems.isEmpty())return;
    pos--;
    if (pos < 0) {
        pos = mItems.count() - 1;
    }
    update();
}

void LetterChooser::choose()  {
    if(mItems.isEmpty())return;

    switch (itemAt(pos).kind) {
    case ActionOk:
        emit okChosen();
        break;
    case ActionCancel:
        emit cancelChosen();
        break;
    case Character:
    default:
        emit select(itemAt(pos).ch);
        break;
    }
}

void LetterChooser::esc()  {
    emit escape();
}

void LetterChooser::paintEvent(QPaintEvent *event) {
    Q_UNUSED ( event )
    QPainter painter(this);

    if(mItems.isEmpty())return;

    int x_bar1 = width() / 3;
    int x_bar2 = 2 * width() / 3;
    int d = 13;

    painter.drawLine(width() / 3, 0, width() / 3, height() - 1);
    painter.drawLine(2 * width() / 3, 0, 2 * width() / 3, height() - 1);

    PixelStr::drawStr(x_bar1 - d, 8, itemAt(pos - 1).label, 16, painter, Qt::AlignRight);
    PixelStr::drawStr(width() / 2, 8, itemAt(pos).label, 16, painter, Qt::AlignHCenter);
    PixelStr::drawStr(x_bar2 + d, 8, itemAt(pos + 1).label, 16, painter);
}
