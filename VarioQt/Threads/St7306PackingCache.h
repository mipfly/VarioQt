#ifndef ST7306PACKINGCACHE_H
#define ST7306PACKINGCACHE_H

#include "St7306FramebufferGeometry.h"

namespace St7306 {

/* Acquire each row once before comparing it. In particular, never compare the
   live mapping and then read it again to copy: Qt may repaint between those
   reads. Equal captured rows already have exactly the bytes in the shadow.
   At the first differing row copy those captured bytes, then acquire the rest
   directly (equality is already false). Only a 1600-byte row is temporary;
   the compact shadow remains 480000 bytes. Read(dst, offset, bytes) acquires
   bytes from the mapping; it is injectable for deterministic repaint tests.
   As in copyCompact, plan must be validated by buildCompactShadow. */
template <typename Read>
inline bool captureCompared(const CompactCopy &plan, uint8_t *shadow, bool previousValid, Read read)
{
    alignas(uint32_t) uint8_t captured[DisplayHeight * 4];
    uint32_t y = 0;
    if (previousValid) {
        bool unchanged = true;
        for (; y < plan.rows; ++y) {
            read(captured, plan.srcFirst + size_t(y) * plan.srcStride, plan.rowBytes);
            uint8_t *const row = shadow + size_t(y) * plan.rowBytes;
            if (std::memcmp(row, captured, plan.rowBytes) != 0) {
                std::memcpy(row, captured, plan.rowBytes);
                unchanged = false;
                ++y;
                break;
            }
        }
        if (unchanged)
            return true;
    }
    if (y == plan.rows)
        return false;
    if (plan.srcStride == plan.rowBytes) {
        read(shadow + size_t(y) * plan.rowBytes, plan.srcFirst + size_t(y) * plan.srcStride,
             size_t(plan.rows - y) * plan.rowBytes);
    } else {
        for (; y < plan.rows; ++y)
            read(shadow + size_t(y) * plan.rowBytes, plan.srcFirst + size_t(y) * plan.srcStride, plan.rowBytes);
    }
    return false;
}

struct PackingContext {
    bool rbw = false, landscape = false, darkTheme = false;
    ChannelOffsets channels = defaultChannelOffsets();
    int neutralCut = 0;

    bool operator==(const PackingContext &o) const
    {
        return rbw == o.rbw && landscape == o.landscape && darkTheme == o.darkTheme &&
               channels.red == o.channels.red && channels.green == o.channels.green &&
               channels.blue == o.channels.blue && neutralCut == o.neutralCut;
    }
};

struct SourceCapture {
    bool compared = false, unchanged = false;
};

/* Three distinct resources: the compact source snapshot, its packed cache,
   and FrameReference's last successful panel payload/eligibility. This class
   owns no payload storage: it remembers which of the two M2 buffers holds
   the latest packing. After a successful M2 swap that buffer is the panel
   reference. Before reuse, copy it into the current working buffer once;
   subsequent suppressed frames need no copy. Never overwrite the panel
   reference with a different source. Transmission failure invalidates only
   the panel reference; the captured source and packed cache stay valid.
   Display thread only; no allocation or I/O. */
class PackingCache {
public:
    void invalidate() { mSourceValid = false; mPackedValid = false; }

    template <typename Read>
    SourceCapture captureWith(const CompactCopy &plan, uint8_t *shadow, Read read)
    {
        SourceCapture result;
        result.compared = mSourceValid;
        result.unchanged = captureCompared(plan, shadow, mSourceValid, read);
        mSourceValid = true;
        if (!result.unchanged)
            mPackedValid = false;
        return result;
    }

    SourceCapture capture(const CompactCopy &plan, const uint8_t *map, uint8_t *shadow)
    {
        return captureWith(plan, shadow, [map](uint8_t *dst, size_t offset, size_t bytes) {
            std::memcpy(dst, map + offset, bytes);
        });
    }

    // Returns true only when the existing packer was actually executed.
    template <typename Pack>
    bool prepare(const PackingContext &context, uint8_t *dst, size_t bytes, Pack pack)
    {
        if (mPackedValid && mSourceValid && mContext == context && mBytes == bytes) {
            if (mPayload != dst)
                std::memcpy(dst, mPayload, bytes);
            mPayload = dst;
            return false;
        }
        pack();
        mPayload = dst;
        mBytes = bytes;
        mContext = context;
        mPackedValid = true;
        return true;
    }

private:
    const uint8_t *mPayload = nullptr;
    size_t mBytes = 0;
    PackingContext mContext;
    bool mSourceValid = false;
    bool mPackedValid = false;
};

} // namespace St7306

#endif // ST7306PACKINGCACHE_H
