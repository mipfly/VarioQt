#include "BoxTypographyRenderer.h"
#include "BoxTypographyFonts.h"
#include "PixelStr.h"
#include <QFontMetrics>
#include <QGlyphRun>
#include <QPainter>
#include <QTextLayout>
#include <cmath>

namespace {
int halfFloor(int n) { return int(std::floor(n / 2.0)); }
}

bool BoxTypographyRenderer::bitmapSize(int n) {
    return n == 14 || n == 15 || n == 16 || n == 18 || n == 19 || n == 22
        || n == 24 || n == 29 || n == 32 || n == 34 || n == 37;
}
bool BoxTypographyRenderer::printableBitmap(const QString &text) {
    for (QChar ch : text) if (ch.unicode() < 32 || ch.unicode() > 126) return false;
    return true;
}
void BoxTypographyRenderer::configure(UiElementDescriptor::NumericFont font, int size) {
    if (mConfigured && font == mFontId && size == mSize) return;
    mConfigured = true; mFontId = font; mSize = size;
    mCached = false; mReady = false; mRaw = QRawFont();
    mNumeric = Ink(); mUnitInk = Ink();
    ++mFontPreparations;
    mFailure = Failure::None;
    if (size < 14 || size > 128) { mFailure = Failure::Size; return; }
    if (font == UiElementDescriptor::NumericFont::Legacy) {
        if (!bitmapSize(size)) mFailure = Failure::Size;
        return;
    }
    const auto &face = BoxTypographyFonts::resolve(font);
    if (face.useLegacy()) { mFailure = Failure::Font; return; }
    // QRawFont(data) has an antialiased engine. Obtain a strictly constrained
    // no-AA engine, then verify exact identity before retaining it. This is the
    // only family lookup and runs outside paint. Never accept an OS substitute.
    mFont = QFont(face.rawFont.familyName());
    mFont.setStyleName(face.rawFont.styleName());
    mFont.setWeight(QFont::Bold); mFont.setPixelSize(size);
    mFont.setHintingPreference(QFont::PreferFullHinting);
    mFont.setStyleStrategy(QFont::StyleStrategy(QFont::NoAntialias | QFont::NoFontMerging | QFont::PreferOutline));
    QRawFont raw = QRawFont::fromFont(mFont);
    bool same = raw.isValid() && raw.familyName() == face.rawFont.familyName()
        && raw.styleName() == face.rawFont.styleName();
    for (const char *tag : {"head", "name", "cmap", "glyf"})
        same = same && raw.fontTable(tag) == face.rawFont.fontTable(tag);
    if (!same) { mFailure = Failure::Font; return; }
    mRaw = raw;
}

bool BoxTypographyRenderer::measure(const QString &text, bool bitmap, int size, Ink &out) {
    out = Ink();
    if (text.isEmpty()) {
        if (bitmap) out.height = size;
        else { QFontMetrics metrics(mFont); out.ascent = metrics.ascent(); out.height = metrics.height(); }
        return true;
    }
    int advance = 0;
    QRect estimated;
    QList<QGlyphRun> runs;
    if (bitmap) {
        if (!printableBitmap(text)) { mFailure = Failure::Glyph; return false; }
        QString copy = text;
        advance = PixelStr::strWidth(copy, size);
        out.height = size; estimated = QRect(0, 0, advance, size);
    } else {
        for (QChar ch : text) {
            // Numeric/time formatting only; no complex-script or surrogate
            // shaping contract is implied. U+2212 is an explicit numeric minus.
            if ((ch.unicode() < 32 || ch.unicode() > 126) && ch.unicode() != 0x2212) {
                mFailure = Failure::Glyph; return false;
            }
            if (!mRaw.supportsCharacter(ch)) { mFailure = Failure::Glyph; return false; }
        }
        QFontMetrics metrics(mFont);
        advance = metrics.horizontalAdvance(text);
        out.ascent = metrics.ascent(); out.height = metrics.height();
        estimated = metrics.boundingRect(text);
        QTextLayout layout(text, mFont);
        QTextOption option; option.setWrapMode(QTextOption::NoWrap);
        option.setTextDirection(Qt::LeftToRight); layout.setTextOption(option);
        layout.beginLayout(); QTextLine line = layout.createLine();
        if (!line.isValid()) { layout.endLayout(); mFailure = Failure::Glyph; return false; }
        line.setLineWidth(100000); layout.endLayout(); runs = layout.glyphRuns();
        for (QGlyphRun &run : runs) {
            // Identity equality is cheap, with no resource/table/glyph hashing.
            if (run.rawFont() != mRaw) { mFailure = Failure::Font; return false; }
            for (quint32 glyph : run.glyphIndexes())
                if (!glyph) { mFailure = Failure::Glyph; return false; }
            auto positions = run.positions();
            for (QPointF &point : positions) point.ry() -= line.ascent();
            run.setPositions(positions);
        }
    }
    const int ox = 64 + qMax(0, -estimated.left()), oy = 64 + qMax(0, -estimated.top());
    const int w = qMax(advance, estimated.width()) + 256, h = estimated.height() + 256;
    if (w <= 0 || h <= 0 || w > 4096 || h > 512 || qint64(w) * h > 1048576) {
        mFailure = Failure::Surface; return false;
    }
    QImage scratch(w, h, QImage::Format_RGB32);
    if (scratch.isNull()) { mFailure = Failure::Surface; return false; }
    scratch.setDevicePixelRatio(1); scratch.fill(Qt::white);
    {
        QPainter p(&scratch); p.setPen(Qt::black); p.setRenderHint(QPainter::TextAntialiasing, false);
        if (bitmap) PixelStr::drawStr(ox, oy, text, size, p);
        else for (const auto &run : runs) p.drawGlyphRun(QPointF(ox, oy), run);
    }
    QRect ink;
    for (int y = 0; y < h; ++y) {
        const QRgb *row = reinterpret_cast<const QRgb *>(scratch.constScanLine(y));
        for (int x = 0; x < w; ++x) {
            if (row[x] != qRgb(0, 0, 0) && row[x] != qRgb(255, 255, 255)) {
                mFailure = Failure::Surface; return false; // fail closed if backend ignores no-AA
            }
            if (row[x] == qRgb(0, 0, 0)) ink = ink.isNull() ? QRect(x, y, 1, 1) : ink.united(QRect(x, y, 1, 1));
        }
    }
    if (ink.isNull()) return true;
    if (ink.left() == 0 || ink.top() == 0 || ink.right() == w - 1 || ink.bottom() == h - 1) {
        mFailure = Failure::Surface; return false;
    }
    out.bounds = ink.translated(-ox, -oy);
    out.image = scratch.copy(ink).convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < out.image.height(); ++y) {
        QRgb *row = reinterpret_cast<QRgb *>(out.image.scanLine(y));
        for (int x = 0; x < out.image.width(); ++x)
            if (row[x] == qRgb(255, 255, 255)) row[x] = qRgba(0, 0, 0, 0);
    }
    return true;
}
bool BoxTypographyRenderer::prepare(const QString &value, const QString &visibleUnit) {
    if (value.size() > 256 || visibleUnit.size() > 256) { mFailure = Failure::Text; mCached = false; mReady = false; return false; }
    if (mCached && value == mValue && visibleUnit == mUnit) return mReady;
    if (!mConfigured || mSize < 14 || mSize > 128
        || (mFontId == UiElementDescriptor::NumericFont::Legacy && !bitmapSize(mSize))) {
        mFailure = Failure::Size; return false;
    }
    if (!mRaw.isValid() && mFontId != UiElementDescriptor::NumericFont::Legacy) {
        mFailure = Failure::Font; return false;
    }
    mCached = true; mReady = false; mValue = value; mUnit = visibleUnit;
    mFailure = Failure::None; ++mRasterBuilds;
    mReady = measure(value, mFontId == UiElementDescriptor::NumericFont::Legacy, mSize, mNumeric)
        && measure(visibleUnit, true, 14, mUnitInk);
    return mReady;
}
BoxTypographyRenderer::Placement BoxTypographyRenderer::placement(int width, int height, bool captioned) const {
    Placement p;
    const int bodyTop = (captioned ? 14 : 0) + 7, bodyHeight = qMax(0, height - 4 - bodyTop);
    const int numericWidth = mNumeric.bounds.width(), unitWidth = mUnitInk.bounds.width();
    p.groupWidth = numericWidth + ((!mUnit.isEmpty() && !mNumeric.bounds.isNull()) ? 6 : 0) + unitWidth;
    const int left = halfFloor(width - p.groupWidth);
    int top;
    if (mFontId == UiElementDescriptor::NumericFont::Legacy) {
        top = bodyTop + halfFloor(bodyHeight - mSize) + mNumeric.bounds.top();
        p.reference = top + mNumeric.bounds.height() - 1;
    } else {
        p.baseline = bodyTop + halfFloor(bodyHeight - mNumeric.height) + mNumeric.ascent;
        top = p.baseline + mNumeric.bounds.top(); p.reference = p.baseline - 1;
    }
    p.numeric = QRect(QPoint(left, top), mNumeric.image.size());
    p.unit = QRect(QPoint(left + numericWidth + (mNumeric.bounds.isNull() ? 0 : 6),
                         p.reference - 2 - mUnitInk.bounds.height() + 1), mUnitInk.image.size());
    return p;
}
void BoxTypographyRenderer::draw(QPainter &painter, const Placement &p) const {
    painter.drawImage(p.numeric.topLeft(), mNumeric.image);
    painter.drawImage(p.unit.topLeft(), mUnitInk.image);
}
