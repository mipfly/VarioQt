#ifndef ST7306FRAMEBUFFERGEOMETRY_H
#define ST7306FRAMEBUFFERGEOMETRY_H

#ifdef Q_OS_WIN
#ifndef FB_ACTIVATE_NOW
#define FB_ACTIVATE_NOW 0
#endif
struct fb_bitfield {
    uint32_t offset;
    uint32_t length;
    uint32_t msb_right;
};
struct fb_var_screeninfo {
    uint32_t xres, yres;
    uint32_t xres_virtual, yres_virtual;
    uint32_t xoffset, yoffset;
    uint32_t bits_per_pixel;
    uint32_t grayscale;
    fb_bitfield red, green, blue, transp;
    uint32_t activate;
};
struct fb_fix_screeninfo {
    uint32_t smem_len;
    uint32_t line_length;
};
#else
#include <linux/fb.h>
#endif

#include <cstdint>
#include <cstring>
#include <type_traits>

#include "St7306FramePacking.h"

/* Framebuffer checks and orientation lookup table of the ST7306 driver
   (Threads/Fb2SPIThread). Free of real ioctl/mmap calls, SPI, GPIO and Qt, so
   the checks and the exact production pixel mapping can be tested on the host.

   The driver maps the first mapLength = yres_virtual * line_length bytes of a
   32 bpp framebuffer. Each frame it copies only the visible rectangle of the
   effective orientation into a compact shadow of CompactShadowBytes (see
   CompactCopy below). Visible pixel (x, y) is at byte offset
       (x + xoffset) * 4 + (y + yoffset) * line_length
   Portrait reads x 0..299, y 0..399 (Qt draws 300 wide x 400 tall); landscape
   reads x 0..399, y 0..299 (400 x 300). Every check is done in 64-bit
   arithmetic, before anything in the mapping is read. */
namespace St7306 {

static_assert(std::is_same<uint32_t, unsigned int>::value,
              "the packers take the lookup table as const unsigned int *");
static_assert(DisplayHeight % 2 == 0, "the lookup table lists pixels in row pairs");

// Upper bound for the mapping.
static const uint64_t MaxMapBytes = 64ull << 20;

/* Compact shadow: the 120000 pixels of either orientation, 4 bytes each,
   row-major and tight (portrait 300 x 400, landscape 400 x 300). */
static const uint32_t CompactShadowBytes = uint32_t(LutEntries) * 4u;

enum class FbStatus {
    Ok,
    GetVarFailed,              // FBIOGET_VSCREENINFO
    PutVarFailed,              // FBIOPUT_VSCREENINFO
    GetFixFailed,              // FBIOGET_FSCREENINFO
    UnsupportedPixelFormat,    // not 32 bpp true colour
    UnsupportedChannelLayout,  // R, G, B not 8 bits each in bytes 0..2
    VisibleAreaTooSmall,       // visible screen smaller than the orientation reads
    VirtualAreaTooSmall,       // visible area + pan offset outside the virtual area
    BadStride,                 // line_length too short for xres_virtual or unaligned
    BadMapLength,              // mapping empty, over MaxMapBytes or over smem_len
    Overflow,                  // mapping length or offsets do not fit 32 bits
    LutOutOfBounds             // a generated offset outside the mapping (internal)
};

inline const char *fbStatusName(FbStatus s)
{
    switch (s) {
    case FbStatus::Ok: return "ok";
    case FbStatus::GetVarFailed: return "FBIOGET_VSCREENINFO failed";
    case FbStatus::PutVarFailed: return "FBIOPUT_VSCREENINFO failed";
    case FbStatus::GetFixFailed: return "FBIOGET_FSCREENINFO failed";
    case FbStatus::UnsupportedPixelFormat: return "unsupported pixel format (need 32 bpp colour)";
    case FbStatus::UnsupportedChannelLayout: return "unsupported channel layout (need 8-bit R, G, B in bytes 0..2)";
    case FbStatus::VisibleAreaTooSmall: return "visible area smaller than the display orientation";
    case FbStatus::VirtualAreaTooSmall: return "visible area and pan offset outside the virtual area";
    case FbStatus::BadStride: return "invalid line length";
    case FbStatus::BadMapLength: return "invalid mapping length";
    case FbStatus::Overflow: return "framebuffer size overflows 32-bit offsets";
    case FbStatus::LutOutOfBounds: return "lookup table offset outside the mapping";
    }
    return "unknown";
}

// The fb_var_screeninfo / fb_fix_screeninfo fields the driver depends on.
struct FbGeometry {
    uint32_t xres, yres;                 // visible
    uint32_t xresVirtual, yresVirtual;
    uint32_t xoffset, yoffset;           // pan position of the visible area
    uint32_t bitsPerPixel;
    uint32_t grayscale;
    uint32_t redOffset, redLength;
    uint32_t greenOffset, greenLength;
    uint32_t blueOffset, blueLength;
    uint32_t lineLength;                 // bytes per row (stride)
    uint32_t memLength;                  // smem_len
};

inline FbGeometry fbGeometryFrom(const fb_var_screeninfo &var, const fb_fix_screeninfo &fix)
{
    FbGeometry g;
    g.xres = var.xres;
    g.yres = var.yres;
    g.xresVirtual = var.xres_virtual;
    g.yresVirtual = var.yres_virtual;
    g.xoffset = var.xoffset;
    g.yoffset = var.yoffset;
    g.bitsPerPixel = var.bits_per_pixel;
    g.grayscale = var.grayscale;
    g.redOffset = var.red.offset;
    g.redLength = var.red.length;
    g.greenOffset = var.green.offset;
    g.greenLength = var.green.length;
    g.blueOffset = var.blue.offset;
    g.blueLength = var.blue.length;
    g.lineLength = fix.line_length;
    g.memLength = fix.smem_len;
    return g;
}

// Bytes mapped and copied per frame (64-bit, so it cannot wrap).
inline uint64_t fbMapLength(const FbGeometry &g)
{
    return uint64_t(g.yresVirtual) * g.lineLength;
}

inline void orientationSize(bool landscape, uint32_t *width, uint32_t *height)
{
    *width = landscape ? uint32_t(DisplayHeight) : uint32_t(DisplayWidth);
    *height = landscape ? uint32_t(DisplayWidth) : uint32_t(DisplayHeight);
}

// Checks that do not depend on the orientation.
inline FbStatus checkFramebufferFormat(const FbGeometry &g)
{
    if (g.bitsPerPixel != 32 || g.grayscale != 0)
        return FbStatus::UnsupportedPixelFormat;

    // Mono tests bytes 0, 1 and 2 of each pixel; rbw reads the channels at their
    // offsets. Accept 8-bit R, G, B in those three bytes, in any order.
    if (g.redLength != 8 || g.greenLength != 8 || g.blueLength != 8)
        return FbStatus::UnsupportedChannelLayout;
    const uint32_t offsets[3] = {g.redOffset, g.greenOffset, g.blueOffset};
    unsigned seen = 0;
    for (uint32_t o : offsets) {
        if (o != 0 && o != 8 && o != 16)
            return FbStatus::UnsupportedChannelLayout;
        seen |= 1u << (o / 8);
    }
    if (seen != 7u)
        return FbStatus::UnsupportedChannelLayout;

    if (uint64_t(g.xoffset) + g.xres > g.xresVirtual || uint64_t(g.yoffset) + g.yres > g.yresVirtual)
        return FbStatus::VirtualAreaTooSmall;

    if (g.lineLength == 0 || g.lineLength % 4 != 0 || uint64_t(g.lineLength) < uint64_t(g.xresVirtual) * 4)
        return FbStatus::BadStride;

    const uint64_t mapLength = fbMapLength(g);
    if (mapLength > UINT32_MAX)
        return FbStatus::Overflow;
    if (mapLength == 0 || mapLength > MaxMapBytes || mapLength > g.memLength)
        return FbStatus::BadMapLength;
    return FbStatus::Ok;
}

/* Full check for one orientation: format, then the visible area the
   orientation reads, then the last byte it reads against the mapping. */
inline FbStatus checkFramebuffer(const FbGeometry &g, bool landscape)
{
    const FbStatus format = checkFramebufferFormat(g);
    if (format != FbStatus::Ok)
        return format;
    uint32_t w, h;
    orientationSize(landscape, &w, &h);
    if (g.xres < w || g.yres < h)
        return FbStatus::VisibleAreaTooSmall;
    // Offsets grow with x and y, so the bottom-right pixel is the furthest.
    const uint64_t last = (uint64_t(g.xoffset) + w - 1) * 4 + (uint64_t(g.yoffset) + h - 1) * g.lineLength;
    if (last + 4 > fbMapLength(g))
        return FbStatus::VirtualAreaTooSmall;
    return FbStatus::Ok;
}

/* Orientation lookup table: exactly LutEntries byte offsets from the start of
   the mapping (and of the shadow copy), in the order the packers consume
   them: for each row pair r, r+1 and each display column c, first (c, r)
   then (c, r+1). Portrait is the identity, display (c, r) = FB (c, r).
   Landscape is a 90 degree clockwise rotation, display (c, r) =
   FB (r, DisplayWidth - 1 - c), so FB (0, 299) is the top-left of the panel.
   Same mapping as the pre-DRV-2A driver, which stored absolute addresses.
   On any error nothing is written to `lut`. */
inline FbStatus buildLut(const FbGeometry &g, bool landscape, uint32_t *lut)
{
    const FbStatus status = checkFramebuffer(g, landscape);
    if (status != FbStatus::Ok)
        return status;

    const uint64_t mapLength = fbMapLength(g);
    const uint64_t stride = g.lineLength;
    for (int pass = 0; pass < 2; ++pass) {   // pass 0 only checks, pass 1 writes
        uint32_t *out = lut;
        for (int row = 0; row < DisplayHeight; row += 2) {
            for (int col = 0; col < DisplayWidth; ++col) {
                for (int dr = 0; dr < 2; ++dr) {
                    const int r = row + dr;
                    const uint64_t x = landscape ? uint64_t(r) : uint64_t(col);
                    const uint64_t y = landscape ? uint64_t(DisplayWidth - 1 - col) : uint64_t(r);
                    const uint64_t offset = (x + g.xoffset) * 4 + (y + g.yoffset) * stride;
                    if (pass == 0) {
                        if (offset % 4 != 0 || offset + 4 > mapLength)
                            return FbStatus::LutOutOfBounds;
                    } else {
                        *out++ = uint32_t(offset);
                    }
                }
            }
        }
    }
    return FbStatus::Ok;
}

/* Reads the framebuffer geometry through `ops` and validates it for the
   given orientation. FBIOPUT_VSCREENINFO is issued only when the framebuffer
   is not already 32 bpp colour, and the geometry is then read back: the
   checks always apply to the effective state. Ops provides
       bool getVar(fb_var_screeninfo &), bool putVar(fb_var_screeninfo &),
       bool getFix(fb_fix_screeninfo &)
   each returning false (errno set) when the ioctl fails. */
template <typename Ops>
inline FbStatus readFramebuffer(Ops &ops, bool landscape, fb_var_screeninfo &var,
                                fb_fix_screeninfo &fix, FbGeometry &geometry, bool *reconfigured)
{
    *reconfigured = false;
    if (!ops.getVar(var))
        return FbStatus::GetVarFailed;
    if (var.bits_per_pixel != 32 || var.grayscale != 0) {
        var.bits_per_pixel = 32;
        var.grayscale = 0;
        *reconfigured = true;
        if (!ops.putVar(var))
            return FbStatus::PutVarFailed;
        if (!ops.getVar(var))
            return FbStatus::GetVarFailed;
    }
    if (!ops.getFix(fix))
        return FbStatus::GetFixFailed;
    geometry = fbGeometryFrom(var, fix);
    return checkFramebuffer(geometry, landscape);
}

/* Per-frame copy of the visible rectangle of one orientation from the mapping
   into the compact shadow: `rows` rows of `rowBytes` bytes, the first at
   `srcFirst` in the mapping, successive ones `srcStride` apart, stored tightly
   (row y at y * rowBytes). Built and fully bounds-checked by buildCompactShadow;
   copyCompact then needs no checks and does not allocate. */
struct CompactCopy {
    uint32_t srcFirst = 0;
    uint32_t srcStride = 0;
    uint32_t rowBytes = 0;
    uint32_t rows = 0;
};

/* Compact offset lookup table plus the matching copy plan, for the effective
   orientation `landscape`. The table lists the same pixels in the same order
   as buildLut, but as byte offsets into the compact shadow:
   (fbX * 4) + fbY * rowBytes, with fbX, fbY the coordinates in the visible
   rectangle (pan offset and stride only appear in the copy plan). All source
   and destination bounds are checked in 64-bit arithmetic: the last byte of
   every source row against the mapping, every table offset against
   CompactShadowBytes. On any error nothing is written to `lut` or `copy`. */
inline FbStatus buildCompactShadow(const FbGeometry &g, bool landscape, uint32_t *lut, CompactCopy *copy)
{
    const FbStatus status = checkFramebuffer(g, landscape);
    if (status != FbStatus::Ok)
        return status;

    uint32_t w, h;
    orientationSize(landscape, &w, &h);
    const uint64_t mapLength = fbMapLength(g);
    const uint64_t rowBytes = uint64_t(w) * 4;
    if (rowBytes * h != CompactShadowBytes)
        return FbStatus::LutOutOfBounds;                    // internal: geometry constants
    const uint64_t first = uint64_t(g.xoffset) * 4 + uint64_t(g.yoffset) * g.lineLength;
    const uint64_t last = first + uint64_t(h - 1) * g.lineLength + rowBytes;   // one past the last byte read
    if (last > mapLength || first > UINT32_MAX)
        return FbStatus::VirtualAreaTooSmall;

    for (int pass = 0; pass < 2; ++pass) {   // pass 0 only checks, pass 1 writes
        uint32_t *out = lut;
        for (int row = 0; row < DisplayHeight; row += 2) {
            for (int col = 0; col < DisplayWidth; ++col) {
                for (int dr = 0; dr < 2; ++dr) {
                    const int r = row + dr;
                    const uint64_t x = landscape ? uint64_t(r) : uint64_t(col);
                    const uint64_t y = landscape ? uint64_t(DisplayWidth - 1 - col) : uint64_t(r);
                    const uint64_t offset = x * 4 + y * rowBytes;
                    if (pass == 0) {
                        if (x >= w || y >= h || offset + 4 > CompactShadowBytes)
                            return FbStatus::LutOutOfBounds;
                    } else {
                        *out++ = uint32_t(offset);
                    }
                }
            }
        }
    }
    copy->srcFirst = uint32_t(first);
    copy->srcStride = g.lineLength;
    copy->rowBytes = uint32_t(rowBytes);
    copy->rows = h;
    return FbStatus::Ok;
}

/* One frame's snapshot: the visible rectangle into the compact shadow (at
   least CompactShadowBytes). `plan` must come from buildCompactShadow for the
   same geometry and a mapping of at least fbMapLength bytes. */
inline void copyCompact(const CompactCopy &plan, const uint8_t *map, uint8_t *shadow)
{
    const uint8_t *src = map + plan.srcFirst;
    if (plan.srcStride == plan.rowBytes) {
        std::memcpy(shadow, src, size_t(plan.rowBytes) * plan.rows);
        return;
    }
    for (uint32_t y = 0; y < plan.rows; ++y) {
        std::memcpy(shadow, src, plan.rowBytes);
        shadow += plan.rowBytes;
        src += plan.srcStride;
    }
}

} // namespace St7306

#endif // ST7306FRAMEBUFFERGEOMETRY_H
