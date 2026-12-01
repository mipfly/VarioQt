#ifndef ST7306FRAMEPACKING_H
#define ST7306FRAMEPACKING_H

#include <cstdint>

/* Hardware-independent part of the ST7306 driver (Threads/Fb2SPIThread):
   turning framebuffer pixels into the panel's RAM format, and the RAM
   window / SPI transfer geometry. Kept free of SPI, GPIO and Qt so that the
   exact production packing can be checked on the host.

   Both panels are 300x400. The pixel source is the driver's lookup table,
   which lists pixels column by column in row pairs (portrait or landscape,
   see St7306::buildLut in St7306FramebufferGeometry.h): for each row pair
   y, y+1 and each column x, first (x, y) then (x, y+1). `fetch(entry)`
   returns the 32-bit framebuffer pixel for one lookup-table entry. */
namespace St7306 {

static const int DisplayWidth = 300;
static const int DisplayHeight = 400;
static const int LutEntries = DisplayWidth * DisplayHeight;   // used entries

static const int MonoFrameBytes = DisplayWidth * DisplayHeight / 8;   // 15000
static const int RbwFrameBytes = DisplayWidth * DisplayHeight / 4;    // 30000
static const int MaxFrameBytes = RbwFrameBytes;
static const int ChunkBytes = 3750;   // spidev default 4 KB limit

/* RAM window and SPI transfer for one frame. mono values are the driver's
   historical constants; rbw ones are from BRW 8735d237 ("600 sub-pixel
   columns from S61 = column addresses 0x05-0x36"). */
struct Transfer {
    uint8_t columnStart;
    uint8_t columnCount;
    uint8_t rowStart;
    uint8_t rowCount;
    int frameBytes;
    int chunkBytes;
    int chunks;
};

inline Transfer transferFor(bool rbw)
{
    Transfer t;
    t.columnStart = rbw ? 5 : 18;
    t.columnCount = rbw ? 50 : 25;
    t.rowStart = 0;
    t.rowCount = 200;
    t.frameBytes = rbw ? RbwFrameBytes : MonoFrameBytes;
    t.chunkBytes = ChunkBytes;
    t.chunks = t.frameBytes / ChunkBytes;
    return t;
}

// ── Mono, 1 bit/pixel (unchanged driver behaviour) ─────────────────────────

// Ink unless all three channels are at or above 0x80; inverted in dark theme.
inline bool monoPixelOn(uint32_t pixel, bool darkTheme)
{
    bool on = !((pixel & 0xFF) >= 0x80 && (pixel & 0xFF00) >= 0x8000 && (pixel & 0xFF0000) >= 0x800000);
    if (darkTheme) on = !on;
    return on;
}

/* 12 columns x 2 rows per 24-bit word.
   Bit layout: P1[11] P2[11] P1[10] P2[10] ... P1[0] P2[0] */
template <typename Fetch>
inline void packMonoFrame(const unsigned int *lut, Fetch fetch, bool darkTheme, uint8_t *out)
{
    const int BLOCK_W = 12;
    int buf_idx = 0;
    const unsigned int *luptr = lut;

    for (int y = 0; y < DisplayHeight; y += 2) {
        for (int x = 0; x < DisplayWidth; x += BLOCK_W) {
            uint32_t word24 = 0;

            for (int i = 0; i < BLOCK_W; ++i) {
                // P1: row y, col x+i
                bool pixel1_on = false;
                if ((x + i) < DisplayWidth)
                    pixel1_on = monoPixelOn(fetch(luptr), darkTheme);
                luptr++;

                // P2: row y+1, col x+i
                bool pixel2_on = false;
                if ((x + i) < DisplayWidth && (y + 1) < DisplayHeight)
                    pixel2_on = monoPixelOn(fetch(luptr), darkTheme);
                luptr++;

                if (pixel1_on) word24 |= (1u << (23 - (2 * i + 1)));
                if (pixel2_on) word24 |= (1u << (23 - 2 * i));
            }

            out[buf_idx++] = (word24 >> 16) & 0xFF;
            out[buf_idx++] = (word24 >> 8)  & 0xFF;
            out[buf_idx++] =  word24        & 0xFF;
        }
    }
}

// ── Red/black/white, 2 bits/pixel (BRW 8735d237) ───────────────────────────

/* Pixel codes, as seen on the panel (BRW): 00 the vendor's white, which has a
   pink cast; 01 a cool white about as bright, matching the mono panel; 10
   red; 11 black. */
enum RbwCode : uint8_t {
    RbwWarmWhite = 0,
    RbwCoolWhite = 1,
    RbwRed = 2,
    RbwBlack = 3
};

// Framebuffer channel bit offsets (fb_var_screeninfo red/green/blue.offset).
struct ChannelOffsets {
    int red;
    int green;
    int blue;
};

inline ChannelOffsets defaultChannelOffsets()
{
    ChannelOffsets c;
    c.red = 16;
    c.green = 8;
    c.blue = 0;
    return c;
}

// Display/NeutralWhite (0..1) -> number of the 64 Bayer cells drawn cool.
inline int rbwNeutralCut(float neutralWhite)
{
    return int(neutralWhite * 64.0f + 0.5f);
}

/* BRW classification:
     R >= 0x80, G < 0x80, B < 0x80   red (in either theme)
     exactly 0x808080                cool white 01
     exactly 0xFFE0C0                warm white 00 (DisplayColors::warmWhite)
     otherwise the mono threshold: dark (in the current theme) is black;
     white is 01, or a Bayer mix of 01/00 when Display/NeutralWhite < 1.
   (px, py) are display coordinates, used only for the Bayer position. */
inline RbwCode classifyRbw(uint32_t pixel, int px, int py, const ChannelOffsets &ch,
                           bool darkTheme, int neutralCut)
{
    static const uint8_t bayer[8][8] = {
        { 0,32, 8,40, 2,34,10,42}, {48,16,56,24,50,18,58,26},
        {12,44, 4,36,14,46, 6,38}, {60,28,52,20,62,30,54,22},
        { 3,35,11,43, 1,33, 9,41}, {51,19,59,27,49,17,57,25},
        {15,47, 7,39,13,45, 5,37}, {63,31,55,23,61,29,53,21}};
    const unsigned r = (pixel >> ch.red) & 0xFF;
    const unsigned g = (pixel >> ch.green) & 0xFF;
    const unsigned b = (pixel >> ch.blue) & 0xFF;
    if (r >= 0x80 && g < 0x80 && b < 0x80)
        return RbwRed;
    if (r == 0x80 && g == 0x80 && b == 0x80)
        return RbwCoolWhite;
    if (r == 0xFF && g == 0xE0 && b == 0xC0)
        return RbwWarmWhite;
    const bool dark = !(r >= 0x80 && g >= 0x80 && b >= 0x80);
    if (dark != darkTheme)
        return RbwBlack;
    return (bayer[py & 7][px & 7] < neutralCut) ? RbwCoolWhite : RbwWarmWhite;
}

/* Packing (vendor fill-format note, fill_cell): a RAM cell is 3 bytes = 6
   columns x 2 rows; each byte holds 2 columns x 2 rows, 2 bits per pixel. For
   the pixel at column parity c (0/1) and row parity r (0/1) the bits are
   A = 7-4c-r (code bit 1) and B = 5-4c-r (code bit 0). The lookup table
   already lists pixels in exactly the order the cells consume them. */
template <typename Fetch>
inline void packRbwFrame(const unsigned int *lut, Fetch fetch, const ChannelOffsets &ch,
                         bool darkTheme, int neutralCut, uint8_t *out)
{
    int buf_idx = 0;
    const unsigned int *luptr = lut;
    for (int y = 0; y < DisplayHeight; y += 2) {
        for (int x = 0; x < DisplayWidth; x += 6) {
            uint8_t cell[3] = {0, 0, 0};
            for (int i = 0; i < 6; ++i) {
                const int c = i & 1;
                for (int r = 0; r < 2; ++r) {
                    RbwCode code = RbwWarmWhite;
                    if ((x + i) < DisplayWidth && (y + r) < DisplayHeight)
                        code = classifyRbw(fetch(luptr), x + i, y + r, ch, darkTheme, neutralCut);
                    luptr++;
                    const int a = 7 - 4 * c - r;
                    if (code & 2) cell[i / 2] |= uint8_t(1u << a);
                    if (code & 1) cell[i / 2] |= uint8_t(1u << (a - 2));
                }
            }
            out[buf_idx++] = cell[0];
            out[buf_idx++] = cell[1];
            out[buf_idx++] = cell[2];
        }
    }
}

} // namespace St7306

#endif // ST7306FRAMEPACKING_H
