#ifndef BOXTYPOGRAPHYRENDERER_H
#define BOXTYPOGRAPHYRENDERER_H

#include "UiElementDescriptor.h"
#include <QFont>
#include <QImage>
#include <QRawFont>

class QPainter;

// One bounded cache per eligible Box. No resource I/O/registration in prepare().
class BoxTypographyRenderer {
public:
    enum class Failure { None, Font, Size, Text, Glyph, Surface };
    struct Placement {
        QRect numeric, unit;
        int groupWidth = 0, reference = 0, baseline = 0;
    };
    // Called from construction/configuration/size setters, never from paint.
    void configure(UiElementDescriptor::NumericFont font, int size);
    bool prepare(const QString &value, const QString &visibleUnit);
    Placement placement(int width, int height, bool captioned) const;
    void draw(QPainter &painter, const Placement &where) const;
    Failure failure() const { return mFailure; }
    quint64 rasterBuilds() const { return mRasterBuilds; }
    quint64 fontPreparations() const { return mFontPreparations; }
    qint64 cachedRasterBytes() const { return qint64(mNumeric.image.bytesPerLine()) * mNumeric.image.height()
        + qint64(mUnitInk.image.bytesPerLine()) * mUnitInk.image.height(); }
    bool configured(UiElementDescriptor::NumericFont font, int size) const { return mConfigured && font == mFontId && size == mSize; }
    static bool bitmapSize(int size);
    static bool printableBitmap(const QString &text);
private:
    struct Ink { QImage image; QRect bounds; int ascent = 0, height = 0; };
    bool measure(const QString &text, bool bitmap, int size, Ink &out);
    UiElementDescriptor::NumericFont mFontId = UiElementDescriptor::NumericFont::Legacy;
    int mSize = 0;
    QFont mFont;
    QRawFont mRaw;
    bool mConfigured = false, mCached = false, mReady = false;
    QString mValue, mUnit;
    Ink mNumeric, mUnitInk;
    Failure mFailure = Failure::None;
    quint64 mRasterBuilds = 0, mFontPreparations = 0;
};
#endif
