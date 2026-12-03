#ifndef ST7306FRAMEPRESENT_H
#define ST7306FRAMEPRESENT_H

#include <cstddef>
#include <cstdint>

#include "St7306DisplayRecovery.h"
#include "St7306DisplayStats.h"
#include "St7306FrameReference.h"

/* The part of one frame cycle after packing: decide, then either suppress the
   frame or wait for TE and transmit it, and keep the reference and the
   optional diagnostics consistent (Threads/Fb2SPIThread::renderFrame).
   Free of Qt, spidev, gpiod and the framebuffer, so the production logic runs
   on the host with an injected clock and a simulated transport. Display
   thread only.

   Path (provided by the driver):
       int64_t nowUs();       monotonic clock, microseconds
       bool waitForTE();      true if a real TE edge was seen (reports its own timeouts)
       bool send();           one complete frame transaction; false = failed or short
       void publish();        diagnostics snapshot (called only with diagnostics on)
   The decision does not depend on the diagnostics: di only observes. */
namespace St7306 {

// Diagnostics times (µs) of the cycle's earlier stages; unused (0) without diagnostics.
struct PresentTimes {
    int64_t start = 0;       // cycle start
    int64_t afterLut = 0;    // after the optional orientation rebuild
    int64_t afterCopy = 0;   // after the shadow copy
    bool sourceCompared = false;
    bool sourceUnchanged = false;
    bool packingExecuted = true;
};

template <typename Path>
inline FrameResult presentFrame(Path &path, FrameReference &ref, uint32_t context, size_t bytes, DisplayInstrument *di,
                                const PresentTimes &pt)
{
    const int64_t packedUs = path.nowUs();      // also the suppression clock, with diagnostics off
    const FrameDecision d = ref.decide(context, bytes, packedUs);
    if (di) {
        di->time(TimShadowCopy, uint64_t(pt.afterCopy - pt.afterLut));
        if (pt.packingExecuted)
            di->time(TimPack, uint64_t(packedUs - pt.afterCopy));
        di->framePrepared(d, pt.sourceCompared, pt.sourceUnchanged, pt.packingExecuted);
    }
    if (d.action == FrameAction::Suppress) {
        // No TE wait, no SPI: neither a success nor a failure of a transmission.
        if (di && di->due(packedUs))
            path.publish();
        return FrameResult::Suppressed;
    }

    const bool gotTe = path.waitForTE();
    const int64_t teDoneUs = di ? path.nowUs() : 0;
    if (di)
        di->beginFrameTx();
    const bool sent = path.send();
    if (di)
        di->endFrameTx();
    const int64_t doneUs = path.nowUs();
    // The reference and its timestamp change only after a complete, successful transaction.
    if (sent)
        ref.commit(context, bytes, doneUs);
    else
        ref.transmitFailed();

    if (di) {
        if (!gotTe)
            di->count(CntTeTimeouts);
        di->time(TimTeWait, uint64_t(teDoneUs - packedUs));
        di->frameSent(sent, bytes, uint64_t(doneUs - teDoneUs), uint64_t(doneUs - pt.start), doneUs);
        if (di->due(doneUs))
            path.publish();
    }
    return sent ? FrameResult::Sent : FrameResult::Failed;
}

} // namespace St7306

#endif // ST7306FRAMEPRESENT_H
