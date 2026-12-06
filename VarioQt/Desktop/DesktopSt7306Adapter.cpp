#include "Desktop/DesktopSt7306Adapter.h"
#include "Threads/St7306FramebufferGeometry.h"
#include <QElapsedTimer>
#include <cstring>

void DesktopSt7306Adapter::buildLutFor(bool landscape, QVector<unsigned int> &lutOut)
{
    uint32_t w = 0, h = 0;
    St7306::orientationSize(landscape, &w, &h);

    St7306::FbGeometry g;
    g.xres = w;
    g.yres = h;
    g.xresVirtual = w;
    g.yresVirtual = h;
    g.xoffset = 0;
    g.yoffset = 0;
    g.bitsPerPixel = 32;
    g.lineLength = w * 4;
    g.memLength = w * h * 4;
    g.grayscale = 0;
    g.redOffset = 16; g.redLength = 8;
    g.greenOffset = 8; g.greenLength = 8;
    g.blueOffset = 0; g.blueLength = 8;

    lutOut.resize(St7306::LutEntries);
    St7306::buildLut(g, landscape, lutOut.data());
}

void DesktopSt7306Adapter::ensureLut(bool landscape)
{
    if (mLutBuilt && mLutLandscape == landscape) return;
    buildLutFor(landscape, mLut);
    mLutLandscape = landscape;
    mLutBuilt = true;
}

void DesktopSt7306Adapter::decodeMono(const uint8_t *packed, const unsigned int *lut, bool landscape, QImage &out)
{
    uint32_t w = 0, h = 0;
    St7306::orientationSize(landscape, &w, &h);
    if (out.width() != int(w) || out.height() != int(h) || out.format() != QImage::Format_RGB32)
        out = QImage(int(w), int(h), QImage::Format_RGB32);

    uint32_t *dst = reinterpret_cast<uint32_t *>(out.bits());
    const int BLOCK_W = 12;
    int bufIdx = 0;
    const unsigned int *luptr = lut;

    for (int y = 0; y < St7306::DisplayHeight; y += 2) {
        for (int x = 0; x < St7306::DisplayWidth; x += BLOCK_W) {
            const uint32_t word24 = (uint32_t(packed[bufIdx]) << 16)
                                  | (uint32_t(packed[bufIdx + 1]) << 8)
                                  |  uint32_t(packed[bufIdx + 2]);
            bufIdx += 3;

            for (int i = 0; i < BLOCK_W; ++i) {
                const uint32_t off1 = *luptr++;
                if ((x + i) < St7306::DisplayWidth) {
                    const bool on1 = (word24 & (1u << (23 - (2 * i + 1)))) != 0;
                    dst[off1 / 4] = on1 ? RgbBlack : RgbCoolWhite;
                }
                const uint32_t off2 = *luptr++;
                if ((x + i) < St7306::DisplayWidth && (y + 1) < St7306::DisplayHeight) {
                    const bool on2 = (word24 & (1u << (23 - 2 * i))) != 0;
                    dst[off2 / 4] = on2 ? RgbBlack : RgbCoolWhite;
                }
            }
        }
    }
}

void DesktopSt7306Adapter::decodeRbw(const uint8_t *packed, const unsigned int *lut, bool landscape, QImage &out)
{
    uint32_t w = 0, h = 0;
    St7306::orientationSize(landscape, &w, &h);
    if (out.width() != int(w) || out.height() != int(h) || out.format() != QImage::Format_RGB32)
        out = QImage(int(w), int(h), QImage::Format_RGB32);

    static const uint32_t palette[4] = {
        RgbWarmWhite, // 0: RbwWarmWhite
        RgbCoolWhite, // 1: RbwCoolWhite
        RgbRed,       // 2: RbwRed
        RgbBlack      // 3: RbwBlack
    };

    uint32_t *dst = reinterpret_cast<uint32_t *>(out.bits());
    int bufIdx = 0;
    const unsigned int *luptr = lut;

    for (int y = 0; y < St7306::DisplayHeight; y += 2) {
        for (int x = 0; x < St7306::DisplayWidth; x += 6) {
            const uint8_t cell[3] = {packed[bufIdx], packed[bufIdx + 1], packed[bufIdx + 2]};
            bufIdx += 3;

            for (int i = 0; i < 6; ++i) {
                const int c = i & 1;
                for (int r = 0; r < 2; ++r) {
                    const uint32_t off = *luptr++;
                    if ((x + i) < St7306::DisplayWidth && (y + r) < St7306::DisplayHeight) {
                        const int a = 7 - 4 * c - r;
                        const uint8_t code = uint8_t((((cell[i / 2] >> a) & 1u) << 1)
                                                   | ((cell[i / 2] >> (a - 2)) & 1u));
                        dst[off / 4] = palette[code & 3];
                    }
                }
            }
        }
    }
}

bool DesktopSt7306Adapter::convertFrame(const QImage &logical, bool rbw, bool landscape, bool darkTheme,
                                        float neutralWhite, bool force)
{
    uint32_t w = 0, h = 0;
    St7306::orientationSize(landscape, &w, &h);
    if (logical.width() != int(w) || logical.height() != int(h)) return false;

    const QImage tight = (logical.format() == QImage::Format_RGB32 || logical.format() == QImage::Format_ARGB32)
        ? logical
        : logical.convertToFormat(QImage::Format_RGB32);

    const int expectedBytes = int(w * h * 4);
    if (!force && mPrevRbw == rbw && mPrevDark == darkTheme && mPrevNeutral == neutralWhite
            && mLutBuilt && mLutLandscape == landscape
            && mPrevLogical.size() == expectedBytes
            && std::memcmp(mPrevLogical.constData(), tight.constBits(), size_t(expectedBytes)) == 0) {
        return false;
    }

    ensureLut(landscape);
    mPrevLogical = QByteArray(reinterpret_cast<const char *>(tight.constBits()), expectedBytes);
    mPrevRbw = rbw;
    mPrevDark = darkTheme;
    mPrevNeutral = neutralWhite;

    const uint8_t *srcBase = reinterpret_cast<const uint8_t *>(mPrevLogical.constData());
    auto fetch = [srcBase](const unsigned int *luptr) -> uint32_t {
        return *reinterpret_cast<const uint32_t *>(srcBase + *luptr);
    };

    const int frameBytes = rbw ? St7306::RbwFrameBytes : St7306::MonoFrameBytes;
    mPacked.resize(frameBytes);

    QElapsedTimer t;
    t.start();
    if (rbw) {
        St7306::packRbwFrame(mLut.constData(), fetch, St7306::defaultChannelOffsets(),
                             darkTheme, St7306::rbwNeutralCut(neutralWhite),
                             reinterpret_cast<uint8_t *>(mPacked.data()));
    } else {
        St7306::packMonoFrame(mLut.constData(), fetch, darkTheme,
                              reinterpret_cast<uint8_t *>(mPacked.data()));
    }
    mLastPackNs = t.nsecsElapsed();

    t.restart();
    if (rbw) {
        decodeRbw(reinterpret_cast<const uint8_t *>(mPacked.constData()), mLut.constData(), landscape, mDecoded);
    } else {
        decodeMono(reinterpret_cast<const uint8_t *>(mPacked.constData()), mLut.constData(), landscape, mDecoded);
    }
    mLastDecodeNs = t.nsecsElapsed();
    return true;
}
