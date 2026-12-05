#ifndef ST7306LANDSCAPEPACKING_H
#define ST7306LANDSCAPEPACKING_H

#include "St7306PortraitPacking.h"

/* DRV-6 M4-E.1: landscape packing candidates; M4-E.2C: B selected by default.

   Build-time selection, one per panel; there is no runtime or user setting:
     ST7306_LANDSCAPE_MONO, ST7306_LANDSCAPE_RBW
       0  accepted generic LUT packer (St7306FramePacking.h)
       1  candidate A: direct scalar affine addressing, no LUT read
       2  candidate B: bounded 8x8 tile transpose + the accepted NEON helper,
          the default for both panels (qualified in M4-E.2A/M4-E.2B)
     ST7306_DISABLE_LANDSCAPE_DIRECT  forces 0 for both panels.
   B needs that panel's accepted NEON helper (ST7306_HAS_NEON_MONO or
   ST7306_HAS_NEON_RBW); without it the selection is the generic LUT packer.
   These macros never affect the portrait selection or its disable flags.

   Landscape: the panel keeps its native 300x400 scan; Qt draws 400x300 and
   the compact shadow is row-major, 1600 bytes x 300 rows. Panel (x, y) is
   compact row 299 - x, column y, the same offset the orientation LUT holds.
   Classification, Bayer (panel coordinates) and the payload are the accepted
   ones; each mono 4-column or RBW 2-column group is an independent byte. */

#ifndef ST7306_LANDSCAPE_MONO
#define ST7306_LANDSCAPE_MONO 2
#endif
#ifndef ST7306_LANDSCAPE_RBW
#define ST7306_LANDSCAPE_RBW 2
#endif
#if ST7306_LANDSCAPE_MONO < 0 || ST7306_LANDSCAPE_MONO > 2 || ST7306_LANDSCAPE_RBW < 0 || ST7306_LANDSCAPE_RBW > 2
#error ST7306_LANDSCAPE_MONO and ST7306_LANDSCAPE_RBW must be 0, 1 or 2
#endif

#if defined(ST7306_DISABLE_LANDSCAPE_DIRECT) || (ST7306_LANDSCAPE_MONO == 2 && !ST7306_HAS_NEON_MONO)
#define ST7306_LANDSCAPE_MONO_SELECTED 0
#else
#define ST7306_LANDSCAPE_MONO_SELECTED ST7306_LANDSCAPE_MONO
#endif
#if defined(ST7306_DISABLE_LANDSCAPE_DIRECT) || (ST7306_LANDSCAPE_RBW == 2 && !ST7306_HAS_NEON_RBW)
#define ST7306_LANDSCAPE_RBW_SELECTED 0
#else
#define ST7306_LANDSCAPE_RBW_SELECTED ST7306_LANDSCAPE_RBW
#endif

namespace St7306 {

// As directPortraitCompatible: plan and effectiveLandscape describe the same
// successful buildCompactShadow result as the retained LUT, so a rejected
// rebuild keeps the previously built orientation and plan.
inline bool directLandscapeCompatible(const CompactCopy &plan, bool effectiveLandscape)
{
    return effectiveLandscape && plan.rowBytes == uint32_t(DisplayHeight * 4) &&
           plan.rows == uint32_t(DisplayWidth);
}

struct LandscapeShadow {
    // Index arithmetic before forming the pointer: never a pointer before the
    // shadow. memcpy: unaligned byte storage, no uint32_t aliasing/lifetime.
    static uint32_t pixel(const uint8_t *shadow, int x, int y)
    {
        uint32_t value;
        std::memcpy(&value, shadow + (size_t(DisplayWidth - 1 - x) * DisplayHeight + size_t(y)) * 4,
                    sizeof value);
        return value;
    }
};

// Candidate A: the generic LUT traversal and bit routing, affine addressing.
inline void packMonoLandscapeDirect(const uint8_t *shadow, bool darkTheme, uint8_t *out)
{
    static_assert(DisplayWidth % 12 == 0 && DisplayHeight % 2 == 0, "whole mono cells");
    for (int y = 0; y < DisplayHeight; y += 2) {
        for (int x = 0; x < DisplayWidth; x += 12) {
            uint32_t word24 = 0;
            for (int i = 0; i < 12; ++i) {
                if (monoPixelOn(LandscapeShadow::pixel(shadow, x + i, y), darkTheme))
                    word24 |= 1u << (22 - 2 * i);
                if (monoPixelOn(LandscapeShadow::pixel(shadow, x + i, y + 1), darkTheme))
                    word24 |= 1u << (23 - 2 * i);
            }
            *out++ = uint8_t(word24 >> 16);
            *out++ = uint8_t(word24 >> 8);
            *out++ = uint8_t(word24);
        }
    }
}

inline void packRbwLandscapeDirect(const uint8_t *shadow, const ChannelOffsets &channels,
                                   bool darkTheme, int neutralCut, uint8_t *out)
{
    static_assert(DisplayWidth % 6 == 0 && DisplayHeight % 2 == 0, "whole RBW cells");
    for (int y = 0; y < DisplayHeight; y += 2) {
        for (int x = 0; x < DisplayWidth; x += 6) {
            uint8_t cell[3] = {0, 0, 0};
            for (int i = 0; i < 6; ++i) {
                const int a = 7 - 4 * (i & 1);
                const RbwCode top = classifyRbw(LandscapeShadow::pixel(shadow, x + i, y), x + i, y,
                                                channels, darkTheme, neutralCut);
                const RbwCode bottom = classifyRbw(LandscapeShadow::pixel(shadow, x + i, y + 1), x + i, y + 1,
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

// Candidate B. Tiles are 8 panel columns x 8 panel rows, x = 0..295; columns
// 296..299 are an exact scalar tail. The last vector load is the 16 bytes at
// offset 479984, ending at the shadow's 480000 bytes; no load crosses it.
inline uint8_t landscapeMonoTailByte(const uint8_t *shadow, int y, bool darkTheme)
{
    uint8_t byte = 0;
    for (int i = 0; i < 4; ++i) {
        if (monoPixelOn(LandscapeShadow::pixel(shadow, 296 + i, y), darkTheme))
            byte |= uint8_t(1u << (6 - 2 * i));
        if (monoPixelOn(LandscapeShadow::pixel(shadow, 296 + i, y + 1), darkTheme))
            byte |= uint8_t(1u << (7 - 2 * i));
    }
    return byte;
}

#if ST7306_HAS_NEON_MONO || ST7306_HAS_NEON_RBW
// Panel columns x..x+3, rows y..y+3: four 16-byte compact spans, a 4x4 uint32
// transpose, four 16-byte tile rows. Byte loads/stores at the interface.
inline void landscapeTransposeFour(const uint8_t *shadow, int x, int y, uint8_t *tile)
{
    const uint32x4_t a = vreinterpretq_u32_u8(vld1q_u8(shadow + (size_t(DisplayWidth - 1 - x) * DisplayHeight + y) * 4));
    const uint32x4_t b = vreinterpretq_u32_u8(vld1q_u8(shadow + (size_t(DisplayWidth - 2 - x) * DisplayHeight + y) * 4));
    const uint32x4_t c = vreinterpretq_u32_u8(vld1q_u8(shadow + (size_t(DisplayWidth - 3 - x) * DisplayHeight + y) * 4));
    const uint32x4_t d = vreinterpretq_u32_u8(vld1q_u8(shadow + (size_t(DisplayWidth - 4 - x) * DisplayHeight + y) * 4));
    const uint32x4x2_t ab = vtrnq_u32(a, b), cd = vtrnq_u32(c, d);
    vst1q_u8(tile,      vreinterpretq_u8_u32(vcombine_u32(vget_low_u32(ab.val[0]), vget_low_u32(cd.val[0]))));
    vst1q_u8(tile + 32, vreinterpretq_u8_u32(vcombine_u32(vget_low_u32(ab.val[1]), vget_low_u32(cd.val[1]))));
    vst1q_u8(tile + 64, vreinterpretq_u8_u32(vcombine_u32(vget_high_u32(ab.val[0]), vget_high_u32(cd.val[0]))));
    vst1q_u8(tile + 96, vreinterpretq_u8_u32(vcombine_u32(vget_high_u32(ab.val[1]), vget_high_u32(cd.val[1]))));
}

// tile[r] holds panel row y + r, columns x..x+7, as 32 RGBA bytes.
inline void landscapeTile8(const uint8_t *shadow, int x, int y, uint8_t tile[8][32])
{
    for (int c = 0; c < 8; c += 4)
        for (int r = 0; r < 8; r += 4)
            landscapeTransposeFour(shadow, x + c, y + r, tile[r] + c * 4);
}
#endif

#if ST7306_HAS_NEON_MONO
inline void packMonoLandscapeTiled(const uint8_t *shadow, bool darkTheme, uint8_t *out)
{
    static_assert(DisplayWidth == 300 && DisplayHeight == 400, "validated landscape geometry");
    alignas(16) uint8_t tile[8][32];   // 256 bytes; no state between tiles or frames
    static const uint8_t topWeights[8] = {64, 16, 4, 1, 64, 16, 4, 1};
    static const uint8_t bottomWeights[8] = {128, 32, 8, 2, 128, 32, 8, 2};
    const uint8x8_t topBits = vld1_u8(topWeights);
    const uint8x8_t bottomBits = vld1_u8(bottomWeights);
    const uint8x8_t invert = vdup_n_u8(darkTheme ? 0 : 255);
    for (int y = 0; y < DisplayHeight; y += 8) {
        for (int x = 0; x < 296; x += 8) {
            landscapeTile8(shadow, x, y, tile);
            for (int r = 0; r < 8; r += 2)
                packMonoPortraitEight(tile[r], tile[r + 1], invert, topBits, bottomBits,
                                      out + size_t((y + r) / 2) * 75 + x / 4);
        }
        for (int r = 0; r < 8; r += 2)
            out[size_t((y + r) / 2) * 75 + 74] = landscapeMonoTailByte(shadow, y + r, darkTheme);
    }
}
#endif

inline uint8_t landscapeRbwByte(uint8_t top0, uint8_t top1, uint8_t bottom0, uint8_t bottom1)
{
    return uint8_t(((top0 & 2) << 6) | ((top0 & 1) << 5) | ((bottom0 & 2) << 5) | ((bottom0 & 1) << 4) |
                   ((top1 & 2) << 2) | ((top1 & 1) << 1) | ((bottom1 & 2) << 1) | (bottom1 & 1));
}

#if ST7306_HAS_NEON_RBW
inline void packRbwLandscapeTiled(const uint8_t *shadow, const ChannelOffsets &channels,
                                  bool darkTheme, int neutralCut, uint8_t *out)
{
    static_assert(DisplayWidth == 300 && DisplayHeight == 400, "validated landscape geometry");
    static const uint8_t topHigh[8] = {128, 8, 128, 8, 128, 8, 128, 8};
    static const uint8_t topLow[8] = {32, 2, 32, 2, 32, 2, 32, 2};
    static const uint8_t bottomHigh[8] = {64, 4, 64, 4, 64, 4, 64, 4};
    static const uint8_t bottomLow[8] = {16, 1, 16, 1, 16, 1, 16, 1};
    alignas(16) uint8_t tile[8][32];   // 256 bytes
    uint8_t neutral[8][8];             // 64 bytes: 320 bytes explicit scratch
    const uint8x8_t one = vdup_n_u8(1);
    for (int y = 0; y < DisplayHeight; y += 8) {
        // Accepted Bayer table and signed neutralCut comparison, panel
        // coordinates; tiles start at multiples of 8, the Bayer x period.
        for (int r = 0; r < 8; ++r)
            for (int c = 0; c < 8; ++c)
                neutral[r][c] = classifyRbw(darkTheme ? 0 : 0xFFFFFF, c, y + r,
                                            channels, darkTheme, neutralCut);
        for (int x = 0; x < 296; x += 8) {
            landscapeTile8(shadow, x, y, tile);
            for (int r = 0; r < 8; r += 2) {
                const uint8x8_t a = classifyRbwEight(tile[r], channels, darkTheme, vld1_u8(neutral[r]));
                const uint8x8_t b = classifyRbwEight(tile[r + 1], channels, darkTheme, vld1_u8(neutral[r + 1]));
                const uint8x8_t top = vorr_u8(vmul_u8(vshr_n_u8(a, 1), vld1_u8(topHigh)),
                                              vmul_u8(vand_u8(a, one), vld1_u8(topLow)));
                const uint8x8_t bottom = vorr_u8(vmul_u8(vshr_n_u8(b, 1), vld1_u8(bottomHigh)),
                                                 vmul_u8(vand_u8(b, one), vld1_u8(bottomLow)));
                const uint8x8_t bits = vorr_u8(top, bottom);
                const uint8x8_t packed = vpadd_u8(bits, bits);
                uint8_t *const o = out + size_t((y + r) / 2) * 150 + x / 2;
                o[0] = vget_lane_u8(packed, 0);
                o[1] = vget_lane_u8(packed, 1);
                o[2] = vget_lane_u8(packed, 2);
                o[3] = vget_lane_u8(packed, 3);
            }
        }
        for (int r = 0; r < 8; r += 2) {
            for (int x = 296; x < DisplayWidth; x += 2) {
                const int py = y + r;
                out[size_t(py / 2) * 150 + x / 2] = landscapeRbwByte(
                    classifyRbw(LandscapeShadow::pixel(shadow, x, py), x, py, channels, darkTheme, neutralCut),
                    classifyRbw(LandscapeShadow::pixel(shadow, x + 1, py), x + 1, py, channels, darkTheme, neutralCut),
                    classifyRbw(LandscapeShadow::pixel(shadow, x, py + 1), x, py + 1, channels, darkTheme, neutralCut),
                    classifyRbw(LandscapeShadow::pixel(shadow, x + 1, py + 1), x + 1, py + 1, channels, darkTheme, neutralCut));
            }
        }
    }
}
#endif

/* Dispatch. Returns false, writing nothing, when the caller must run the
   generic LUT packer: selection 0, or not the validated effective landscape
   plan. With selection 0 the call folds to a constant false. */
inline bool packMonoLandscape(const CompactCopy &plan, bool effectiveLandscape,
                              const uint8_t *shadow, bool darkTheme, uint8_t *out)
{
#if ST7306_LANDSCAPE_MONO_SELECTED == 0
    (void)plan; (void)effectiveLandscape; (void)shadow; (void)darkTheme; (void)out;
    return false;
#else
    if (!directLandscapeCompatible(plan, effectiveLandscape))
        return false;
#if ST7306_LANDSCAPE_MONO_SELECTED == 1
    packMonoLandscapeDirect(shadow, darkTheme, out);
#else
    packMonoLandscapeTiled(shadow, darkTheme, out);
#endif
    return true;
#endif
}

inline bool packRbwLandscape(const CompactCopy &plan, bool effectiveLandscape, const uint8_t *shadow,
                             const ChannelOffsets &channels, bool darkTheme, int neutralCut, uint8_t *out)
{
#if ST7306_LANDSCAPE_RBW_SELECTED == 0
    (void)plan; (void)effectiveLandscape; (void)shadow; (void)channels; (void)darkTheme;
    (void)neutralCut; (void)out;
    return false;
#else
    if (!directLandscapeCompatible(plan, effectiveLandscape))
        return false;
#if ST7306_LANDSCAPE_RBW_SELECTED == 1
    packRbwLandscapeDirect(shadow, channels, darkTheme, neutralCut, out);
#else
    packRbwLandscapeTiled(shadow, channels, darkTheme, neutralCut, out);
#endif
    return true;
#endif
}

} // namespace St7306

#endif
