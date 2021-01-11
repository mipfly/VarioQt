#include "MagicBox.h"

#include <QPainter>
#include "Ui/Utils/PixelStr.h"
#include "Ui/Utils/UiElementDescriptor.h"

MagicBox::MagicBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicUiElement(parent)
{
    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    resize(uiDescriptor.with,mUiElementDescriptor.height);
}

MagicBox::MagicBox(QWidget *parent) : BasicUiElement(parent)
{

}

bool MagicBox::border() const
{
    return mUiElementDescriptor.border;
}

void MagicBox::setBorder(bool border)
{
    mUiElementDescriptor.border = border;
}

QString MagicBox::caption() const
{
    return mUiElementDescriptor.caption;
}

void MagicBox::setCaption(const QString &caption)
{
    mUiElementDescriptor.caption = caption;
}

int MagicBox::width() const
{
    return mUiElementDescriptor.with;
}

void MagicBox::setWidth(int width)
{
    mUiElementDescriptor.with = width;
    resize(mUiElementDescriptor.with,mUiElementDescriptor.height);
}

int MagicBox::height() const
{
    return mUiElementDescriptor.height;
}

void MagicBox::setHeight(int height)
{
    mUiElementDescriptor.height = height;
    resize(mUiElementDescriptor.with,mUiElementDescriptor.height);
}

void MagicBox::setUnit(const QString &unit)
{
    mUiElementDescriptor.unit = unit;
}

void MagicBox::setValue(const QString &value)
{
    mValue = value;
    update();
}

void MagicBox::setHideUnit(bool hideUnit)
{
    mUiElementDescriptor.hideUnit = hideUnit;
}

void MagicBox::setValueHeight(int valueHeight)
{
    mUiElementDescriptor.valueHeight = valueHeight;
}

void MagicBox::setUnitHeight(int unitHeight)
{
    mUiElementDescriptor.unitHeight = unitHeight;
}

void MagicBox::paintEvent(QPaintEvent *event)
{
    Q_UNUSED( event )
    QPainter painter(this);
    painter.setPen(QPen(QColor("black")));

    if(mUiElementDescriptor.border == true)
    {
        painter.drawLine(0, 0, width() - 1, 0);
        painter.drawLine(width() - 1, 0, width() - 1, height() - 1);
        painter.drawLine(0, height() - 1, width() - 1, height() - 1);
        painter.drawLine(0, 0, 0, height() - 1);
    }

    int captionHeight = 0;
    int unitStrWidth = 0;

    bool whiteCaption = mUiElementDescriptor.extra2=="wc";
    QPen blackPen(QColor("black"));
    QPen whitePen(QColor("white"));

    if(mUiElementDescriptor.caption !="")
    {
        if(!whiteCaption)painter.fillRect(0,0, width() - 1, 14, QColor("black"));

        if(whiteCaption)
            painter.setPen(blackPen);
        else
            painter.setPen(whitePen);
        PixelStr::drawStr(2, 0, mUiElementDescriptor.caption, 14, painter, Qt::AlignLeft);
        captionHeight = 14;
    }
    painter.setPen(blackPen);

    if(mUiElementDescriptor.unit != "" && !mUiElementDescriptor.hideUnit)
    {
        if(mUiElementDescriptor.caption!="")
        {
            if(whiteCaption)
                painter.setPen(blackPen);
            else
                painter.setPen(whitePen);
            PixelStr::drawStr(width()-1, 0, mUiElementDescriptor.unit, 14, painter, Qt::AlignRight);
        }
        else
        {
            int un_y = (height() + captionHeight - mUiElementDescriptor.unitHeight) / 2;

            unitStrWidth = PixelStr::strWidth(mUiElementDescriptor.unit,mUiElementDescriptor.unitHeight);
            int un_x = width() - unitStrWidth - 3;
            PixelStr::drawStr(un_x, un_y, mUiElementDescriptor.unit, mUiElementDescriptor.unitHeight, painter);
        }

    }
    painter.setPen(blackPen);
    int y = (height() + captionHeight - mUiElementDescriptor.valueHeight) / 2;
    int x = width()-unitStrWidth - 6;
    PixelStr::drawStr(x, y, mValue, mUiElementDescriptor.valueHeight, painter, Qt::AlignRight);
}
