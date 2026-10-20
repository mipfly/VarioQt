// SPDX-License-Identifier: GPL-3.0-or-later
#include "BatteryRasterRenderer.h"
#include "BatteryRasterData/Glyphs.h" // separately licensed OFL-1.1 font data
#include <QString>
#include <cstring>

namespace {
QImage canvas(int width)
{
    QImage image(width, 12, QImage::Format_Mono);
    image.setColorTable({qRgb(255, 255, 255), qRgb(0, 0, 0)});
    // QImage::fill need not initialize unused scanline bytes. Initialize the
    // complete one-bit buffer, including padding, before placing black ink.
    std::memset(image.bits(), 0, size_t(image.bytesPerLine() * image.height()));
    image.setDevicePixelRatio(1.0);
    image.setDotsPerMeterX(3780);
    image.setDotsPerMeterY(3780);
    return image;
}
bool usable(const BatteryPresentationBinding::Value &value)
{
    // Defensive contract check, not qualification, clamping or an SOC policy.
    return value.percentageValid && value.percentage >= 0 && value.percentage <= 100;
}
void rectangle(QImage &image, int x0, int y0, int x1, int y1)
{
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
            image.setPixel(x, y, 1);
}
}

QImage BatteryRasterRenderer::graphic(const BatteryPresentationBinding::Value &value)
{
    QImage image = canvas(28);
    rectangle(image, 1, 1, 24, 1);
    rectangle(image, 1, 10, 24, 10);
    rectangle(image, 1, 2, 1, 9);
    rectangle(image, 24, 2, 24, 9);
    rectangle(image, 25, 4, 26, 7);
    if (usable(value)) {
        const int bars = (value.percentage + 19) / 20;
        for (int i = 0; i < bars; ++i)
            rectangle(image, 3 + 4 * i, 3, 5 + 4 * i, 8);
    } else {
        static const char *const question[] = {
            "01110", "10001", "00001", "00010", "00100", "00000", "00100"
        };
        for (int y = 0; y < 7; ++y)
            for (int x = 0; x < 5; ++x)
                if (question[y][x] == '1')
                    image.setPixel(11 + x, 2 + y, 1);
    }
    return image;
}

QImage BatteryRasterRenderer::percent(const BatteryPresentationBinding::Value &value)
{
    const QString text = usable(value) ? QString::number(value.percentage) + '%' : "--";
    int width = text.size() - 1;
    for (const QChar ch : text) {
        const int index = ch == '%' ? 10 : ch == '-' ? 11 : ch.unicode() - '0';
        width += BatteryRasterData::glyphs[index].width;
    }
    QImage image = canvas(24);
    int cursor = (24 - width) / 2;
    for (const QChar ch : text) {
        const int index = ch == '%' ? 10 : ch == '-' ? 11 : ch.unicode() - '0';
        const auto &glyph = BatteryRasterData::glyphs[index];
        for (int y = 0; y < glyph.height; ++y)
            for (int x = 0; x < glyph.width; ++x)
                if (glyph.rows[y][x] == '1')
                    image.setPixel(cursor + x, 10 + glyph.top + y, 1);
        cursor += glyph.width + 1;
    }
    return image;
}
