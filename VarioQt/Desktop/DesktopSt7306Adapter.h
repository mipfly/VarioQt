#ifndef DESKTOPST7306ADAPTER_H
#define DESKTOPST7306ADAPTER_H
#if !defined(VARIOQT_DESKTOP) || defined(__arm__) || defined(__aarch64__)
#error DesktopSt7306Adapter requires the native Desktop build
#endif

#include <QByteArray>
#include <QImage>
#include <QVector>
#include <cstdint>

class DesktopSt7306Adapter {
public:
    static constexpr uint32_t RgbBlack     = 0xFF000000u;
    static constexpr uint32_t RgbRed       = 0xFFFF0000u;
    static constexpr uint32_t RgbCoolWhite = 0xFFFFFFFFu;
    static constexpr uint32_t RgbWarmWhite = 0xFFFFE0C0u;

    DesktopSt7306Adapter() = default;

    // Converts a tight 32-bpp logical framebuffer (300x400 or 400x300) through
    // production St7306 packing and decodes the packed bytes back to RGB32.
    // Returns false if the logical frame is unchanged since the last call (unless force=true).
    bool convertFrame(const QImage &logical, bool rbw, bool landscape, bool darkTheme,
                      float neutralWhite, bool force = false);

    const QByteArray &packedBytes() const { return mPacked; }
    const QImage &decodedImage() const { return mDecoded; }
    qint64 lastPackNs() const { return mLastPackNs; }
    qint64 lastDecodeNs() const { return mLastDecodeNs; }

    static void buildLutFor(bool landscape, QVector<unsigned int> &lutOut);
    static void decodeMono(const uint8_t *packed, const unsigned int *lut, bool landscape, QImage &out);
    static void decodeRbw(const uint8_t *packed, const unsigned int *lut, bool landscape, QImage &out);

private:
    void ensureLut(bool landscape);

    bool mLutBuilt = false;
    bool mLutLandscape = false;
    QVector<unsigned int> mLut;
    QByteArray mPrevLogical;
    QByteArray mPacked;
    QImage mDecoded;
    bool mPrevRbw = false;
    bool mPrevDark = false;
    float mPrevNeutral = -1.0f;
    qint64 mLastPackNs = 0;
    qint64 mLastDecodeNs = 0;
};

#endif // DESKTOPST7306ADAPTER_H
