#include "MagicBox.h"
#include "Avionics/FlightDataRouter.h"

#include <QPainter>
#include <QDebug>
#include "Ui/Utils/BoxColourFlags.h"
#include "Ui/Utils/BoxTypographyRenderer.h"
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

MagicBox::~MagicBox() = default;

void MagicBox::enableNumericTypography()
{
    mTypography.reset(new BoxTypographyRenderer);
    setTypography(mUiElementDescriptor.numericFont, mUiElementDescriptor.valueLayout);
}

void MagicBox::setTypography(UiElementDescriptor::NumericFont font, UiElementDescriptor::ValueLayout layout)
{
    using Font = UiElementDescriptor::NumericFont;
    using Layout = UiElementDescriptor::ValueLayout;
    const bool knownFont = font == Font::Legacy || font == Font::RobotoCondensedBold
        || font == Font::BarlowCondensedBold || font == Font::DejaVuCondensedBold;
    if (!knownFont || (layout != Layout::Legacy && layout != Layout::CenteredInlineUnit)
        || (layout == Layout::Legacy && font != Font::Legacy)) {
        font = Font::Legacy; layout = Layout::Legacy;
        if (!mTypographyWarned) {
            qWarning("MagicBox: invalid typography identifiers; using complete legacy configuration");
            mTypographyWarned = true;
        }
    }
    mUiElementDescriptor.numericFont = font; mUiElementDescriptor.valueLayout = layout;
    if (mTypography && layout == Layout::CenteredInlineUnit)
        mTypography->configure(font, mUiElementDescriptor.valueHeight);
    update();
}

void MagicBox::paintCenteredDecoration(QPainter &painter)
{
    const int W = width(), H = height();
    const auto lc = ChamferUtils::computeLocalChamfers(pos().x(), pos().y(), W, H,
                            ApplicationManager::instance().landscapeMode());
    if (!lc.isEmpty()) ChamferUtils::applyClipPath(painter, W, H, lc);
    const BoxColourFlags &style = colourFlags();
    // Before the border, caption and the transparent typography layers.
    if (style.warmBackground) painter.fillRect(0, 0, W, H, DisplayColors::warmWhite());
    painter.setPen(Qt::black);
    if (mUiElementDescriptor.border) {
        if (!lc.isEmpty()) ChamferUtils::drawChamferedBorder(painter, W, H, lc);
        else {
            painter.drawLine(0, 0, W - 1, 0); painter.drawLine(W - 1, 0, W - 1, H - 1);
            painter.drawLine(0, H - 1, W - 1, H - 1); painter.drawLine(0, 0, 0, H - 1);
        }
    }
    if (!mUiElementDescriptor.caption.isEmpty()) {
        const bool wc = style.whiteCaption;
        if (!wc) painter.fillRect(0, 0, W - 1, 14, style.captionBand());
        painter.setPen(wc ? Qt::black : Qt::white);
        const int left = lc.isEmpty() ? 2 : qMax(2, ChamferUtils::minLeftX(lc, 0, 14, H));
        PixelStr::drawStr(left, 0, mUiElementDescriptor.caption, 14, painter, Qt::AlignLeft);
    }
    painter.setPen(Qt::black);
}

void MagicBox::paintEvent(QPaintEvent *event)
{
    if (mTypography && mUiElementDescriptor.valueLayout == UiElementDescriptor::ValueLayout::CenteredInlineUnit) {
        const QString unit = mUiElementDescriptor.hideUnit ? QString() : mUiElementDescriptor.unit;
        if (mTypography->configured(mUiElementDescriptor.numericFont, mUiElementDescriptor.valueHeight)
            && mTypography->prepare(mValue, unit)) {
            QPainter painter(this); paintCenteredDecoration(painter);
            mTypography->draw(painter, mTypography->placement(width(), height(), !caption().isEmpty()));
            return;
        }
        if (!mTypographyWarned) {
            qWarning() << "MagicBox: typography unavailable; legacy fallback, or -- marker if unsafe; reason"
                       << int(mTypography->failure()) << "(once per Box)";
            mTypographyWarned = true;
        }
        // A complete original fallback is safe only with valid original bitmap
        // sizes and printable bounded input. Never call PixelStr's unsafe size
        // default, silently replace Unicode with '?', or truncate at embedded NUL.
        const bool safe = BoxTypographyRenderer::bitmapSize(mUiElementDescriptor.valueHeight)
            && mValue.size() <= 256 && BoxTypographyRenderer::printableBitmap(mValue)
            && unit.size() <= 256 && BoxTypographyRenderer::printableBitmap(unit)
            && (!caption().isEmpty() || unit.isEmpty() || BoxTypographyRenderer::bitmapSize(mUiElementDescriptor.unitHeight));
        if (!safe) {
            QPainter painter(this); paintCenteredDecoration(painter);
            PixelStr::drawStr(width() / 2, (height() + (caption().isEmpty() ? 0 : 14) - 14) / 2,
                              QStringLiteral("--"), 14, painter, Qt::AlignHCenter);
            return;
        }
    }
    paintLegacy(event);
}

bool MagicBox::border() const
{
    return mUiElementDescriptor.border;
}

void MagicBox::setBorder(bool border)
{
    mUiElementDescriptor.border = border;
    if (mTypography && mUiElementDescriptor.valueLayout == UiElementDescriptor::ValueLayout::CenteredInlineUnit) update();
}

QString MagicBox::caption() const
{
    return mUiElementDescriptor.caption;
}

void MagicBox::setCaption(const QString &caption)
{
    mUiElementDescriptor.caption = caption;
    if (mTypography && mUiElementDescriptor.valueLayout == UiElementDescriptor::ValueLayout::CenteredInlineUnit) update();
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
    if (mTypography && mUiElementDescriptor.valueLayout == UiElementDescriptor::ValueLayout::CenteredInlineUnit) update();
}

void MagicBox::setValue(const QString &value)
{
    mValue = value;
    update();
}

void MagicBox::setHideUnit(bool hideUnit)
{
    mUiElementDescriptor.hideUnit = hideUnit;
    if (mTypography && mUiElementDescriptor.valueLayout == UiElementDescriptor::ValueLayout::CenteredInlineUnit) update();
}

void MagicBox::setValueHeight(int valueHeight)
{
    mUiElementDescriptor.valueHeight = valueHeight;
    if (mTypography && mUiElementDescriptor.valueLayout == UiElementDescriptor::ValueLayout::CenteredInlineUnit) {
        mTypography->configure(mUiElementDescriptor.numericFont, valueHeight); update();
    }
}

void MagicBox::setUnitHeight(int unitHeight)
{
    mUiElementDescriptor.unitHeight = unitHeight;
    if (mTypography && mUiElementDescriptor.valueLayout == UiElementDescriptor::ValueLayout::CenteredInlineUnit) update();
}

void MagicBox::paintLegacy(QPaintEvent *event)
{
    Q_UNUSED( event )
    QPainter painter(this);

    const int W = width(), H = height();
    const QVector<LocalChamfer> lc =
        ChamferUtils::computeLocalChamfers(pos().x(), pos().y(), W, H,
                                           ApplicationManager::instance().landscapeMode());
    if (!lc.isEmpty())
        ChamferUtils::applyClipPath(painter, W, H, lc);

    const BoxColourFlags &style = colourFlags();
    if (style.warmBackground)
        painter.fillRect(0, 0, W, H, DisplayColors::warmWhite());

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

    bool whiteCaption = style.whiteCaption;
    QPen blackPen(QColor("black"));
    QPen whitePen(QColor("white"));

    if (mUiElementDescriptor.caption != "") {
        if (!whiteCaption) painter.fillRect(0, 0, W - 1, 14, style.captionBand());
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

const BoxColourFlags &MagicBox::colourFlags()
{
    // Parsed once per extra2 value; subclasses may assign the descriptor later.
    if (!mColourFlagsParsed || mColourFlagsSource != mUiElementDescriptor.extra2) {
        mColourFlags = BoxColourFlags::parse(mUiElementDescriptor.extra2);
        mColourFlagsSource = mUiElementDescriptor.extra2;
        mColourFlagsParsed = true;
    }
    return mColourFlags;
}

void MagicBox::watchFlightSourceInvalidation()
{
    connect(&FlightDataRouter::instance(), &FlightDataRouter::sourceStateInvalidated,
            this, [this](quint64) { setValue("--"); }, Qt::DirectConnection);
}
