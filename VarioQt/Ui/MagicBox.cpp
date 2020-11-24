#include "MagicBox.h"

#include <QPainter>
#include "Ui/Utils/PixelStr.h"

MagicBox::MagicBox(QWidget *parent) : QWidget(parent)
{

}

bool MagicBox::border() const
{
    return mBorder;
}

void MagicBox::setBorder(bool border)
{
    mBorder = border;
}

QString MagicBox::caption() const
{
    return mCaption;
}

void MagicBox::setCaption(const QString &caption)
{
    mCaption = caption;
}

int MagicBox::width() const
{
    return mWidth;
}

void MagicBox::setWidth(int width)
{
    mWidth = width;
    resize(mWidth,height());
}

int MagicBox::height() const
{
    return mHeight;
}

void MagicBox::setHeight(int height)
{
    mHeight = height;
    resize(width(),mHeight);
}

void MagicBox::setUnit(const QString &unit)
{
    mUnit = unit;
}

void MagicBox::setValue(const QString &value)
{
    mValue = value;
    update();
}

void MagicBox::setHideUnit(bool hideUnit)
{
    mHideUnit = hideUnit;
}

void MagicBox::setValueHeight(int valueHeight)
{
    mValueHeight = valueHeight;
}

void MagicBox::setUnitHeight(int unitHeight)
{
    mUnitHeight = unitHeight;
}

void MagicBox::paintEvent(QPaintEvent *event)
{
    Q_UNUSED( event )
    QPainter painter(this);
    painter.setPen(QPen(QColor("black")));

    if(mBorder == true)
    {
        painter.drawLine(0, 0, width() - 1, 0);
        painter.drawLine(width() - 1, 0, width() - 1, height() - 1);
        painter.drawLine(0, height() - 1, width() - 1, height() - 1);
        painter.drawLine(0, 0, 0, height() - 1);
    }

    int captionHeight = 0;
    int unitStrWidth = 0;

    if(mCaption !="")
    {
        painter.fillRect(0,0, width() - 1, 14, QColor("black"));
        painter.setPen(QPen(QColor("white")));
        PixelStr::drawStr(width()/2, 0, mCaption, 14, painter, Qt::AlignHCenter);
        captionHeight = 14;
    }
    painter.setPen(QPen(QColor("black")));

    if(mUnit != "" && !mHideUnit)
    {
        int un_y = (height() + captionHeight - mUnitHeight) / 2;

        unitStrWidth = PixelStr::strWidth(mUnit,mUnitHeight);
        int un_x = width() - unitStrWidth - 3;
        PixelStr::drawStr(un_x, un_y, mUnit, mUnitHeight, painter);
    }

    int y = (height() + captionHeight - mValueHeight) / 2;
    int x = width()-unitStrWidth - 6;
    PixelStr::drawStr(x, y, mValue, mValueHeight, painter, Qt::AlignRight);
}
