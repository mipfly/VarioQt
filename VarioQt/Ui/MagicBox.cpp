#include "MagicBox.h"
#include "Avionics/FlightDataRouter.h"

#include <QPainter>
#include "Ui/Utils/ChamferUtils.h"
#include "Ui/Utils/PixelStr.h"
#include "Ui/Utils/UiElementDescriptor.h"
#include "Application/ApplicationManager.h"

MagicBox::MagicBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicUiElement(parent)
{
    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    resize(uiDescriptor.with,uiDescriptor.height);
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

    const int W = width(), H = height();
    const QVector<LocalChamfer> lc =
        ChamferUtils::computeLocalChamfers(pos().x(), pos().y(), W, H,
                                           ApplicationManager::instance().landscapeMode());
    if (!lc.isEmpty())
        ChamferUtils::applyClipPath(painter, W, H, lc);

    painter.setPen(QPen(QColor("black")));

    if (mUiElementDescriptor.border) {
        if (!lc.isEmpty())
            ChamferUtils::drawChamferedBorder(painter, W, H, lc);
        else {
            painter.drawLine(0, 0, W - 1, 0);
            painter.drawLine(W - 1, 0, W - 1, H - 1);
            painter.drawLine(0, H - 1, W - 1, H - 1);
            painter.drawLine(0, 0, 0, H - 1);
        }
    }

    int captionHeight = 0;
    int unitStrWidth  = 0;

    bool whiteCaption = mUiElementDescriptor.extra2 == "wc";
    QPen blackPen(QColor("black"));
    QPen whitePen(QColor("white"));

    if (mUiElementDescriptor.caption != "") {
        if (!whiteCaption) painter.fillRect(0, 0, W - 1, 14, QColor("black"));
        painter.setPen(whiteCaption ? blackPen : whitePen);

        int capLeft = lc.isEmpty() ? 2 : qMax(2, ChamferUtils::minLeftX(lc, 0, 14, H));
        PixelStr::drawStr(capLeft, 0, mUiElementDescriptor.caption, 14, painter, Qt::AlignLeft);
        captionHeight = 14;
    }
    painter.setPen(blackPen);

    if (mUiElementDescriptor.unit != "" && !mUiElementDescriptor.hideUnit) {
        if (mUiElementDescriptor.caption != "") {
            painter.setPen(whiteCaption ? blackPen : whitePen);
            int capRight = lc.isEmpty() ? W - 1 : qMin(W - 1, ChamferUtils::maxRightX(lc, 0, 14, W, H));
            PixelStr::drawStr(capRight, 0, mUiElementDescriptor.unit, 14, painter, Qt::AlignRight);
        } else {
            int un_y = (H + captionHeight - mUiElementDescriptor.unitHeight) / 2;
            unitStrWidth = PixelStr::strWidth(mUiElementDescriptor.unit, mUiElementDescriptor.unitHeight);
            int unRight = lc.isEmpty() ? W - 3 : qMin(W - 3, ChamferUtils::maxRightX(lc, un_y, mUiElementDescriptor.unitHeight, W, H));
            PixelStr::drawStr(unRight - unitStrWidth, un_y, mUiElementDescriptor.unit, mUiElementDescriptor.unitHeight, painter);
        }
    }

    painter.setPen(blackPen);
    int y        = (H + captionHeight - mUiElementDescriptor.valueHeight) / 2;
    int valRight = lc.isEmpty() ? W - unitStrWidth - 6
                                : qMin(W - unitStrWidth - 6, ChamferUtils::maxRightX(lc, y, mUiElementDescriptor.valueHeight, W, H));
    PixelStr::drawStr(valRight, y, mValue, mUiElementDescriptor.valueHeight, painter, Qt::AlignRight);
}

void MagicBox::watchFlightSourceInvalidation()
{
    connect(&FlightDataRouter::instance(), &FlightDataRouter::sourceStateInvalidated,
            this, [this](quint64) { setValue("--"); }, Qt::DirectConnection);
}
