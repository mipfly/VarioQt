#ifndef ST7306FRAMEREFERENCE_H
#define ST7306FRAMEREFERENCE_H

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "St7306FramePacking.h"

/* Exact reference of what the ST7306 panel shows, for suppressing redundant
   frame transmissions (Threads/Fb2SPIThread). Free of Qt, spidev, gpiod and
   the framebuffer, so the production decision logic runs on the host with an
   injectable clock. Display thread only.

   One reference payload exists, and it is not copied: the driver packs into
   buffer(), and a frame that was transmitted completely is *kept* by
   swapping the two buffers (commit), so the previous frame costs one more
   buffer (MaxFrameBytes) instead of a second copy, and no copy per frame.
   The comparison is an exact byte comparison of the whole packed payload
   (memcmp), never a hash.

   Two separate facts are kept:
   - the payload of the last frame transmitted successfully (havePayload):
     what "identical frame" in the diagnostics compares with (cleared only by
     a failed transmission, as before);
   - eligibility: the payload is known to be what the panel shows *and* is
     still interpreted the same way. Only an eligible reference may suppress.
     It is cleared by invalidate() and by a failed transmission, and a
     different `context` (effective orientation, theme) is never eligible.

   A frame is suppressed only if it is eligible, equal to the reference and
   the forced-refresh interval has not elapsed since the last complete
   successful transmission. The timestamp moves only on commit(). */
namespace St7306 {

// Internal conservative full-refresh interval (not a setting): 1000 ms.
static const int64_t ForcedRefreshUs = 1000000;

enum class FrameAction {
    Send,        // transmit: no eligible reference, or the frame differs
    SendForced,  // transmit although identical: the forced-refresh interval elapsed
    Suppress     // identical to what the panel shows: neither TE wait nor SPI
};

struct FrameDecision {
    FrameAction action = FrameAction::Send;
    bool identical = false;   // exactly equal to the last successfully transmitted payload (diagnostics meaning)
};

class FrameReference {
public:
    // The packed frame is built here (and stays until the next buffer() use).
    uint8_t *buffer() { return mBuf[mWrite]; }
    const uint8_t *packed() const { return mBuf[mWrite]; }
    // The last frame transmitted successfully (valid if havePayload()).
    const uint8_t *reference() const { return mBuf[mWrite ^ 1]; }

    bool havePayload() const { return mHavePayload; }
    bool eligible() const { return mEligible; }
    uint32_t context() const { return mContext; }
    int64_t lastSuccessUs() const { return mLastSuccessUs; }

    /* Panel content or its interpretation is uncertain (panel init, reset or
       recovery, LUT rebuilt or rejected, framebuffer opened): the next frame
       must be transmitted. The payload is kept for the diagnostics meaning
       of "identical". */
    void invalidate() { mEligible = false; }

    /* A transmission failed or was short: the panel content is unknown. */
    void transmitFailed()
    {
        mEligible = false;
        mHavePayload = false;
    }

    /* Decision for the frame just packed into buffer() (`bytes` long) in
       `context`, at monotonic time nowUs. */
    FrameDecision decide(uint32_t context, size_t bytes, int64_t nowUs) const
    {
        FrameDecision d;
        d.identical = mHavePayload && bytes == mBytes && std::memcmp(mBuf[mWrite], mBuf[mWrite ^ 1], bytes) == 0;
        if (!d.identical || !mEligible || context != mContext) {
            d.action = FrameAction::Send;
            return d;
        }
        // Clock stepping backwards is treated as elapsed (conservative).
        const bool due = nowUs < mLastSuccessUs || nowUs - mLastSuccessUs >= ForcedRefreshUs;
        d.action = due ? FrameAction::SendForced : FrameAction::Suppress;
        return d;
    }

    /* The frame in buffer() was transmitted completely and successfully at
       nowUs: it becomes the reference, the timestamp moves, and the other
       buffer becomes the next packing target. */
    void commit(uint32_t context, size_t bytes, int64_t nowUs)
    {
        mWrite ^= 1;
        mBytes = bytes;
        mContext = context;
        mLastSuccessUs = nowUs;
        mHavePayload = true;
        mEligible = true;
    }

    static size_t storageBytes() { return sizeof(mBuf); }

private:
    uint8_t mBuf[2][MaxFrameBytes];
    int mWrite = 0;
    size_t mBytes = 0;
    uint32_t mContext = 0;
    int64_t mLastSuccessUs = 0;
    bool mHavePayload = false;
    bool mEligible = false;
};

} // namespace St7306

#endif // ST7306FRAMEREFERENCE_H
