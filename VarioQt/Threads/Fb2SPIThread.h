/*
VarioQt
Copyright (C) 2019  SC TechSwarm SRL

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef FB2SPITHREAD_H
#define FB2SPITHREAD_H

#include <atomic>
#include <condition_variable>
#include <fstream>
#include <mutex>
#ifndef Q_OS_WIN
#include <linux/fb.h> // framebuffer structs, defines etc.
#endif

#include "Utils/fbfmwk.h"
#include "StoppableThread.h"
#include "St7306FramePacking.h"
#include "St7306FramebufferGeometry.h"
#include "St7306FrameSync.h"
#include "St7306DisplayRecovery.h"
#include "St7306DisplayReport.h"
#include "St7306DisplayStats.h"
#include "St7306FrameReference.h"
#include "St7306FramePresent.h"
#include "St7306PackingCache.h"

// Forward declare gpiod structures to avoid exposing gpiod in header
struct gpiod_chip;
struct gpiod_line;

class Fb2SPIThread: public StoppableThread
{
public:
    Fb2SPIThread();
    ~Fb2SPIThread();

    /* Hides StoppableThread::stop() (not virtual; callers use the concrete
       type: OneXBootstrap, HardwareManager). Also wakes the frame loop, which
       exits without starting another frame, completing at most the frame
       already in progress (St7306FrameSync.h). A stop is final. */
    void stop();

    /* Display availability, readable from any thread. Failures stay inside
       this thread: the driver never stops the application and controls no
       other service (St7306DisplayRecovery.h). */
    St7306::DisplayState displayState() const { return mStatus.state(); }
    St7306::IoError displayFailure() const { return mStatus.lastFailure(); }
    uint32_t displayFailureCount() const { return mStatus.failureCount(); }

    /* LCD frame sync (TE on PE5) as last seen by the display thread, readable
       from any thread: Unknown until the first frame, Present while edges
       arrive, Missing after TeMissAfter waits in a row without one (the
       driver then paces frames on a timer, see waitForTE()). */
    enum class TeStatus { Unknown, Present, Missing, NoLine };
    static TeStatus teStatus() { return TeStatus(sTeStatus.load(std::memory_order_relaxed)); }
    static uint32_t teEdges() { return sTeEdges.load(std::memory_order_relaxed); }

protected:
    void run() Q_DECL_OVERRIDE;

private:
    /* Update/stop requests, orientation and theme, shared with other
       threads. run() reads orientation and theme once per frame. */
    St7306::FrameSync mSync;
    St7306::DisplayStatus mStatus;
    // Display-thread messages to the main thread, at most 16 waiting.
    St7306::BoundedReporter mReporter;

    // GPIO pin definitions
    // For Allwinner chips: GPIO# = (port * 32) + pin
    // PE0 = Port E (4) * 32 + 0 = 128
    // PE4 = Port E (4) * 32 + 4 = 132
    // Adjust these if your chip uses different port numbering
    static const int GPIO_PORT_E_BASE = 128;  // Port E base GPIO number
    static const int PIN_DC  = GPIO_PORT_E_BASE + 0;   // PE0
    static const int PIN_RST = GPIO_PORT_E_BASE + 4;  // PE4
    static const int PIN_TE  = GPIO_PORT_E_BASE + 5;  // PE5 — LCD frame sync input
    // CS is handled by hardware SPI

    /* Panel resources (SPI device, GPIO lines) and framebuffer resources are
       acquired, used and released by the display thread only (run()); the
       destructor releases anything left after the thread has finished. */
    int fd = -1; // SPI file descriptor

    struct fb_fix_screeninfo finfo;
    struct fb_var_screeninfo vinfo;

    // GPIO control using libgpiod (only DC and RST, CS is hardware controlled)
    struct gpiod_chip *gpio_chip = nullptr;
    struct gpiod_line *line_dc = nullptr;
    struct gpiod_line *line_rst = nullptr;
    struct gpiod_line *line_te = nullptr;       // PE5: edge-event mode (preferred)
    struct gpiod_line *line_te_poll = nullptr;  // PE5: plain-input mode (polling fallback)

    // Framebuffer mapping (run()).
    int mFbFd = -1;
    uint8_t *mFbMap = nullptr;
    size_t mFbLength = 0;
    St7306::IoError mFbError;

    /* Shadow buffer: a copy of the visible rectangle of the framebuffer taken
       once per frame, before packing and before waiting for TE, so the packed
       frame does not change while it is built and sent. It is compact
       (St7306::CompactShadowBytes, tight rows), allocated once per
       framebuffer session. The copy is not synchronised with Qt's painting: a
       frame captured during a repaint shows a partial update, corrected by
       the next frame. Display thread only. */
    uint8_t *shadow_buffer = nullptr;
    // How the frame is copied into it: always matches luTable (effective orientation).
    St7306::CompactCopy mShadowCopy;

    // Validated framebuffer geometry (St7306FramebufferGeometry.h), set in run().
    St7306::FbGeometry mFbGeometry{};

    // Orientation lookup table: byte offsets into the compact shadow_buffer, each
    // checked (St7306::buildCompactShadow).
    uint32_t luTable[St7306::LutEntries];

    /* Two ST7306 panels are supported, chosen by PANEL in the validated
       /etc/onex/hardware.conf (Hardware/DisplayPanel.h; the process has
       already ended if it is invalid, so no LCD access is possible):
         mono  300x400 black/white, 1 bit/pixel        = 15000-byte frame
         rbw   YDP420H003-V3 red/black/white: every pixel is two side-by-side
               sub-pixels (black/white + black/red), so 2 bits/pixel
               = 30000-byte frame. Sending it a mono frame fills half of it. */
    /* Read once in the constructor and fixed for the process: recovery
       re-initialises the panel with this same profile only. */
    const bool mRbwPanel;
    /* rbw: Bayer cut (0..64) from Display/NeutralWhite, the share of white
       pixels drawn in the cool white state 01 instead of the vendor's warm
       00 (default 1: all of them). */
    const int mNeutralCut;
    const St7306::Transfer mTransfer;

    /* Optional diagnostics (Display/Diagnostics, read once): when enabled,
       run() creates mDiag (instrument, publisher thread, snapshot scratch);
       when disabled mDiag stays null and no diagnostics are written.
       Source equality, packed equality and the refresh clock are unconditional. */
    const bool mDiagnostics;
    const int mDiagnosticsIntervalS;
    struct Diagnostics;
    Diagnostics *mDiag = nullptr;
    void diagPublish(const char *reason, bool final);
    void diagStop();

    // Framebuffer channel positions, for telling red from black (rbw).
    St7306::ChannelOffsets mChannels = St7306::defaultChannelOffsets();

    /* Packed frame ready to send, in the larger (rbw) size, and the exact
       reference of what the panel shows: two buffers swapped on a successful
       transmission (St7306FrameReference.h). Frames equal to the reference
       are not transmitted (St7306FramePresent.h); the reference is
       invalidated whenever the panel content or its interpretation is
       uncertain. Display thread only; independent of the diagnostics. */
    St7306::FrameReference mFrameRef;
    St7306::PackingCache mPackingCache;

    /* Current command/frame transaction: its first failure is kept and
       every later SPI/GPIO operation of it is skipped (display thread). */
    St7306::Transaction mTx;

    // spidev / gpiod access for St7306::writeCommand and sendFrame.
    struct Bus {
        Fb2SPIThread &d;
        int setLine(St7306::PanelLine line, int level);
        long write(const uint8_t *data, size_t size);
    };

    // Display-thread state of the frame being built.
    St7306::LutOrientation mLut{false};
    St7306::EventThrottle mTeTimeouts{60000};
    /* TE fallback: after TeMissAfter consecutive 200 ms waits without an
       edge the line is treated as dead and each wait becomes a pacing delay
       of TeFallbackPeriodUs since the previous frame, still ending early on
       an edge, which restores normal TE sync. */
    static const int TeMissAfter = 3;
    static const int64_t TeFallbackPeriodUs = 60000;
    int mTeMisses = 0;
    int64_t mLastTeWaitEndUs = 0;
    static std::atomic<int> sTeStatus;
    static std::atomic<uint32_t> sTeEdges;
    void setTeStatus(TeStatus s) { sTeStatus.store(int(s), std::memory_order_relaxed); }
    std::chrono::steady_clock::time_point mStarted;
    int64_t elapsedMs() const;

    // Private methods
    bool initSpi();
    bool initGpio();
    void deinitGpio();
    void setGpio(int pin, int value);

    // Display session (St7306::runDisplaySession), display thread only.
    bool acquirePanel();
    bool initPanel();
    void releasePanel();
    St7306::FrameResult renderFrame(const St7306::FrameState &state);

    // ST7306 specific functions
    void st7306_init();
    void st7306_init_rbw();
    void buildFrameBuffer(bool darkTheme);
    void buildFrameBufferRbw(bool darkTheme);
    bool sendFrameToLcd();
    void st7306_write_cmd(uint8_t cmd);
    void st7306_write_cmd_with_data(uint8_t cmd, const uint8_t *data, int len);
    bool waitForTE();  // returns true if a real TE edge was received, false if timed out

    bool openFramebuffer(bool landscape);
    void closeFramebuffer();
    bool computeLuTable(bool rotate);

    // Display thread: report through the main thread (St7306DisplayReport.h).
    void report(QtMsgType type, const QString &text);

public slots:
    void forceUpdate();
    void setDarkTheme(bool dark);
    void setLandscapeMode(bool landscapeActive);
};

#endif // FB2SPITHREAD_H
