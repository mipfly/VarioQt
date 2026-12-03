#ifndef ST7306PORTRAITPACKING_H
#define ST7306PORTRAITPACKING_H

#include "St7306FramebufferGeometry.h"

namespace St7306 {

// plan and effectiveLandscape describe the same successful buildCompactShadow
// result as the retained LUT. Source stride/pan affect capture, not the tight
// shadow. In particular use the built orientation after a rejected rebuild.
inline bool directPortraitCompatible(const CompactCopy &plan, bool effectiveLandscape)
{
    return !effectiveLandscape && plan.rowBytes == uint32_t(DisplayWidth * 4) &&
           plan.rows == uint32_t(DisplayHeight);
}

// Only captured shadow bytes are read. memcpy keeps the reader valid for
// unaligned byte storage and avoids uint32_t aliasing/lifetime assumptions.
struct PortraitRows {
    const uint8_t *first;
    const uint8_t *second;

    PortraitRows(const uint8_t *shadow, int y)
        : first(shadow + size_t(y) * DisplayWidth * 4), second(first + DisplayWidth * 4) {}

    static uint32_t pixel(const uint8_t *row, int x)
    {
        uint32_t value;
        std::memcpy(&value, row + size_t(x) * 4, sizeof value);
        return value;
    }
};

// Exact M3 traversal: (x,y), (x,y+1), then the next column. The validated
// 300x400 portrait rectangle has no partial 12x2 or 6x2 cells.
inline void packMonoPortrait(const uint8_t *shadow, bool darkTheme, uint8_t *out)
{
    static_assert(DisplayWidth % 12 == 0 && DisplayHeight % 2 == 0, "whole mono cells");
    for (int y = 0; y < DisplayHeight; y += 2) {
        const PortraitRows rows(shadow, y);
        for (int x = 0; x < DisplayWidth; x += 12) {
            uint32_t word24 = 0;
            for (int i = 0; i < 12; ++i) {
                if (monoPixelOn(PortraitRows::pixel(rows.first, x + i), darkTheme))
                    word24 |= 1u << (22 - 2 * i);
                if (monoPixelOn(PortraitRows::pixel(rows.second, x + i), darkTheme))
                    word24 |= 1u << (23 - 2 * i);
            }
            *out++ = uint8_t(word24 >> 16);
            *out++ = uint8_t(word24 >> 8);
            *out++ = uint8_t(word24);
        }
    }
}

inline void packRbwPortrait(const uint8_t *shadow, const ChannelOffsets &channels,
                            bool darkTheme, int neutralCut, uint8_t *out)
{
    static_assert(DisplayWidth % 6 == 0 && DisplayHeight % 2 == 0, "whole RBW cells");
    for (int y = 0; y < DisplayHeight; y += 2) {
        const PortraitRows rows(shadow, y);
        for (int x = 0; x < DisplayWidth; x += 6) {
            uint8_t cell[3] = {0, 0, 0};
            for (int i = 0; i < 6; ++i) {
                const int a = 7 - 4 * (i & 1);
                const RbwCode top = classifyRbw(PortraitRows::pixel(rows.first, x + i), x + i, y,
                                                channels, darkTheme, neutralCut);
                const RbwCode bottom = classifyRbw(PortraitRows::pixel(rows.second, x + i), x + i, y + 1,
                                                   channels, darkTheme, neutralCut);
                if (top & 2) cell[i / 2] |= uint8_t(1u << a);
                if (top & 1) cell[i / 2] |= uint8_t(1u << (a - 2));
                if (bottom & 2) cell[i / 2] |= uint8_t(1u << (a - 1));
                if (bottom & 1) cell[i / 2] |= uint8_t(1u << (a - 3));
            }
            *out++ = cell[0];
            *out++ = cell[1];
            *out++ = cell[2];
        }
    }
}

} // namespace St7306

#endif
