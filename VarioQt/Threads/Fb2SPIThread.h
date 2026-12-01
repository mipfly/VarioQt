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
#include <linux/fb.h> // framebuffer structs, defines etc.

#include "Utils/fbfmwk.h"
#include "StoppableThread.h"
#include "St7306FramePacking.h"
#include "St7306FramebufferGeometry.h"
#include "St7306FrameSync.h"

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

protected:
    void run() Q_DECL_OVERRIDE;

private:
    /* Update/stop requests, orientation and theme, shared with other
       threads. run() reads orientation and theme once per frame. */
    St7306::FrameSync mSync;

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

    int fd; // SPI file descriptor

    struct fb_fix_screeninfo finfo;
    struct fb_var_screeninfo vinfo;

    // GPIO control using libgpiod (only DC and RST, CS is hardware controlled)
    struct gpiod_chip *gpio_chip;
    struct gpiod_line *line_dc;
    struct gpiod_line *line_rst;
    struct gpiod_line *line_te;       // PE5: edge-event mode (preferred)
    struct gpiod_line *line_te_poll;  // PE5: plain-input mode (polling fallback)

    /* Shadow buffer: a copy of the framebuffer taken once per frame, before
       packing and before waiting for TE, so the packed frame does not change
       while it is built and sent. The copy is not synchronised with Qt's
       painting: a frame captured during a repaint shows a partial update,
       corrected by the next frame. Display thread only. */
    uint8_t *shadow_buffer;

    // Validated framebuffer geometry (St7306FramebufferGeometry.h), set in run().
    St7306::FbGeometry mFbGeometry{};

    // Orientation lookup table: byte offsets into shadow_buffer, each checked
    // against the mapping length (St7306::buildLut).
    uint32_t luTable[St7306::LutEntries];

    /* Two ST7306 panels are supported, chosen by the "Display/Panel" setting
       (Hardware/DisplayPanel.h):
         mono  300x400 black/white, 1 bit/pixel        = 15000-byte frame
         rbw   YDP420H003-V3 red/black/white: every pixel is two side-by-side
               sub-pixels (black/white + black/red), so 2 bits/pixel
               = 30000-byte frame. Sending it a mono frame fills half of it. */
    bool mRbwPanel = false;
    /* rbw: Bayer cut (0..64) from Display/NeutralWhite, the share of white
       pixels drawn in the cool white state 01 instead of the vendor's warm
       00 (default 1: all of them). */
    int mNeutralCut = 64;
    St7306::Transfer mTransfer = St7306::transferFor(false);

    // Framebuffer channel positions, for telling red from black (rbw).
    St7306::ChannelOffsets mChannels = St7306::defaultChannelOffsets();

    // Pre-built packed frame ready to send, sized for the larger (rbw) format.
    uint8_t mFrameBuffer[St7306::MaxFrameBytes];

    // Private methods
    void writeSpi(const uint8_t *data, size_t size);
    void initSpi();
    void initGpio();
    void deinitGpio();
    void setGpio(int pin, int value);

    // ST7306 specific functions
    void st7306_init();
    void st7306_init_rbw();
    void buildFrameBuffer(bool darkTheme);
    void buildFrameBufferRbw(bool darkTheme);
    void sendFrameToLcd();
    void st7306_write_cmd(uint8_t cmd);
    void st7306_write_cmd_with_data(uint8_t cmd, const uint8_t *data, int len);
    bool waitForTE();  // returns true if a real TE edge was received, false if timed out

    bool openFramebuffer(int &fbFd, uint8_t *&fbp, size_t &mapLength, bool landscape);
    bool computeLuTable(bool rotate);

    // Display thread: report through the main thread (St7306DisplayReport.h).
    void report(QtMsgType type, const QString &text);

public slots:
    void forceUpdate();
    void setDarkTheme(bool dark);
    void setLandscapeMode(bool landscapeActive);
};

#endif // FB2SPITHREAD_H
