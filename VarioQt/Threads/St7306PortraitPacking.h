#ifndef ST7306PORTRAITPACKING_H
#define ST7306PORTRAITPACKING_H

#include "St7306FramebufferGeometry.h"

#if (defined(__ARM_NEON) || defined(__ARM_NEON__)) && !defined(ST7306_DISABLE_NEON_MONO)
#define ST7306_HAS_NEON_MONO 1
#include <arm_neon.h>
#else
#define ST7306_HAS_NEON_MONO 0
#endif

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
inline void packMonoPortraitScalar(const uint8_t *shadow, bool darkTheme, uint8_t *out)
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

#if ST7306_HAS_NEON_MONO
// Eight columns from each row produce two bytes. RGB permutations do not
// affect the AND of the three high bits; alpha (channel 3) is never used.
// vld4 reads exactly 32 bytes per row, including for unaligned shadows.
inline void packMonoPortraitEight(const uint8_t *top, const uint8_t *bottom,
                                  uint8x8_t invert, uint8x8_t topBits,
                                  uint8x8_t bottomBits, uint8_t *out)
{
    const uint8x8x4_t a = vld4_u8(top);
    const uint8x8x4_t b = vld4_u8(bottom);
    const uint8x8_t high = vdup_n_u8(0x80);
    const uint8x8_t brightA = vcge_u8(vand_u8(vand_u8(a.val[0], a.val[1]), a.val[2]), high);
    const uint8x8_t brightB = vcge_u8(vand_u8(vand_u8(b.val[0], b.val[1]), b.val[2]), high);
    // Light theme: ink unless all RGB >= 128; dark theme: the inverse.
    const uint8x8_t inkA = veor_u8(brightA, invert);
    const uint8x8_t inkB = veor_u8(brightB, invert);
    uint8x8_t bits = vorr_u8(vand_u8(inkA, topBits), vand_u8(inkB, bottomBits));
    bits = vpadd_u8(bits, bits);
    bits = vpadd_u8(bits, bits);
    out[0] = vget_lane_u8(bits, 0);
    out[1] = vget_lane_u8(bits, 1);
}

inline void packMonoPortraitNeon(const uint8_t *shadow, bool darkTheme, uint8_t *out)
{
    static_assert(DisplayWidth == 300 && DisplayHeight == 400, "validated portrait geometry");
    static const uint8_t topWeights[8] = {64, 16, 4, 1, 64, 16, 4, 1};
    static const uint8_t bottomWeights[8] = {128, 32, 8, 2, 128, 32, 8, 2};
    const uint8x8_t topBits = vld1_u8(topWeights);
    const uint8x8_t bottomBits = vld1_u8(bottomWeights);
    const uint8x8_t invert = vdup_n_u8(darkTheme ? 0 : 255);
    for (int y = 0; y < DisplayHeight; y += 2) {
        const PortraitRows rows(shadow, y);
        // 24 columns are two unchanged 12x2 / 3-byte cells. Emit six bytes
        // without any intermediate frame or row buffer.
        for (int x = 0; x < 288; x += 24) {
            packMonoPortraitEight(rows.first + x * 4, rows.second + x * 4,
                                  invert, topBits, bottomBits, out);
            packMonoPortraitEight(rows.first + (x + 8) * 4, rows.second + (x + 8) * 4,
                                  invert, topBits, bottomBits, out + 2);
            packMonoPortraitEight(rows.first + (x + 16) * 4, rows.second + (x + 16) * 4,
                                  invert, topBits, bottomBits, out + 4);
            out += 6;
        }
        // Last 12-column cell: exactly eight vector pixels plus four scalar
        // pixels. Never load across a row or beyond the compact shadow.
        packMonoPortraitEight(rows.first + 288 * 4, rows.second + 288 * 4,
                              invert, topBits, bottomBits, out);
        uint8_t tail = 0;
        for (int i = 0; i < 4; ++i) {
            if (monoPixelOn(PortraitRows::pixel(rows.first, 296 + i), darkTheme))
                tail |= uint8_t(1u << (6 - 2 * i));
            if (monoPixelOn(PortraitRows::pixel(rows.second, 296 + i), darkTheme))
                tail |= uint8_t(1u << (7 - 2 * i));
        }
        out[2] = tail;
        out += 3;
    }
}
#endif

inline void packMonoPortrait(const uint8_t *shadow, bool darkTheme, uint8_t *out)
{
#if ST7306_HAS_NEON_MONO
    packMonoPortraitNeon(shadow, darkTheme, out);
#else
    packMonoPortraitScalar(shadow, darkTheme, out);
#endif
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
