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

#include "Fb2SPIThread.h"
#include "St7306DisplayReport.h"
#include "St7306LandscapePacking.h"
#include "St7306PortraitPacking.h"

#include <QtDebug>
#include <iostream>
#include <fstream>
#include <cstdio>
#include <cstring>
#include <cerrno>
#include <new>
#include <algorithm>

#include "Utils/spidev.h"
#include "Hardware/DisplayPanel.h"
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <pthread.h>
#include <sched.h>
#include <sys/syscall.h>
#include <time.h>

#ifdef __ARMEL__
#include <gpiod.h>
#endif

static const int BITS_PER_PIXEL = 32;

// ST7306 Commands
static const uint8_t ST7306_SWRESET = 0x01;
static const uint8_t ST7306_SLPOUT = 0x11;
static const uint8_t ST7306_DISPOFF = 0x28;
static const uint8_t ST7306_DISPON = 0x29;
static const uint8_t ST7306_CASET = 0x2A;
static const uint8_t ST7306_RASET = 0x2B;
static const uint8_t ST7306_RAMWR = 0x2C;
static const uint8_t ST7306_TEON = 0x35;
static const uint8_t ST7306_MADCTL = 0x36;
static const uint8_t ST7306_LPM = 0x39;
static const uint8_t ST7306_DTFORM = 0x3A;
static const uint8_t ST7306_GATESET = 0xB0;
static const uint8_t ST7306_FRCTRL = 0xB2;
static const uint8_t ST7306_GTUPEQH = 0xB3;
static const uint8_t ST7306_GTUPEQL = 0xB4;
static const uint8_t ST7306_GATETIMING = 0x62;
static const uint8_t ST7306_SOUEQ = 0xB7;
static const uint8_t ST7306_PNLSET = 0xB8;
static const uint8_t ST7306_GAMAMS = 0xB9;
static const uint8_t ST7306_GCTRL = 0xC0;
static const uint8_t ST7306_VSHPCTRL = 0xC1;
static const uint8_t ST7306_VSLPCTRL = 0xC2;
static const uint8_t ST7306_VSHNCTRL = 0xC4;
static const uint8_t ST7306_VSLNCTRL = 0xC5;
static const uint8_t ST7306_VSHLSEL = 0xC9;
static const uint8_t ST7306_AUTOPWRCTRL = 0xD0;
static const uint8_t ST7306_BSTEN = 0xD1;
static const uint8_t ST7306_NVMLOADCTRL = 0xD6;
static const uint8_t ST7306_OSCSET = 0xD8;

static uint8_t spi_mode = SPI_MODE_0;  // Mode 0 for ST7306
static uint8_t spi_bits = 8;
/* SPI clock. The bus radiates lines at multiples of the clock and of its
   half and quarter; 29.54 MHz (audio PLL 1536 MHz / 52) is the fastest the
   T113 makes whose clock and half-clock lines all stay over 2 MHz clear of
   the GNSS bands (BDS B1I, GPS L1 / Galileo E1, GLONASS L1), and whose
   quarter-clock lines miss GPS/Galileo and BDS. 32-33 MHz put lines on
   GLONASS (1600), BDS (1560) and GPS L1 (1576 MHz). */
static uint32_t spi_speed = 29538461;
static uint16_t spi_delay = 0;

static_assert(ST7306_CASET == St7306::CmdCaset && ST7306_RASET == St7306::CmdRaset &&
              ST7306_RAMWR == St7306::CmdRamwr, "frame commands of St7306::sendFrame");

/* No hardware is touched here: run() acquires the SPI device and the GPIO
   lines and initialises the panel on the display thread, where a failure is
   reported and recovered (St7306DisplayRecovery.h) instead of terminating
   the application. The panel profile is read once and never changes. */
// Optional diagnostics (Display/Diagnostics=1): see St7306DisplayStats.h.
static const char *const DisplayStatsPath = "/tmp/onex-display-stats";

static int64_t monotonicUs()
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return int64_t(ts.tv_sec) * 1000000 + ts.tv_nsec / 1000;
}

static uint64_t threadCpuNs()
{
    struct timespec ts;
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) != 0)
        return 0;
    return uint64_t(ts.tv_sec) * 1000000000ull + uint64_t(ts.tv_nsec);
}

struct Fb2SPIThread::Diagnostics {
    St7306::DisplayInstrument instrument;
    St7306::StatsPublisher publisher;
    St7306::Snapshot snapshot;
    int64_t attemptStartUs = 0;
    Diagnostics(const St7306::StatsHeader &h, int64_t nowUs)
        : instrument(h, nowUs), publisher(DisplayStatsPath, St7306::readBootId()) {}
};

// Display thread, diagnostics enabled: close the interval and hand it over.
void Fb2SPIThread::diagPublish(const char *reason, bool final)
{
    const int64_t now = monotonicUs();
    const St7306::FrameSync::Counters c = mSync.counters();
    St7306::RequestCounters rc;
    rc.requests = c.requests;
    rc.coalesced = c.coalesced;
    rc.requestWakeups = c.requestWakeups;
    rc.periodicWakeups = c.periodicWakeups;
    rc.orientationChanges = c.orientationChanges;
    rc.themeChanges = c.themeChanges;
    struct timespec boot;
    const int64_t bootMs = clock_gettime(CLOCK_BOOTTIME, &boot) == 0
            ? int64_t(boot.tv_sec) * 1000 + boot.tv_nsec / 1000000 : 0;
    mDiag->instrument.takeSnapshot(mDiag->snapshot, now, now / 1000, threadCpuNs(), rc, mStatus.state(),
                                   mSync.state(), reason, final, bootMs);
    if (!final)
        mDiag->publisher.offer(mDiag->snapshot);
    else if (!mDiag->publisher.publishFinal(mDiag->snapshot))      // bounded wait
        report(QtWarningMsg, "ST7306: final diagnostics snapshot not written within 1 s");
}

/* Display thread: ends the publisher, waiting at most 1 s; a writer still
   blocked in the kernel is detached (its state is shared, St7306DisplayStats.h)
   so the display thread, and application shutdown, never wait for it. */
void Fb2SPIThread::diagStop()
{
    if (!mDiag->publisher.stop())
        report(QtWarningMsg, "ST7306: diagnostics writer still blocked after 1 s; detached");
}

Fb2SPIThread::Fb2SPIThread()
    : mReporter(this),
      mRbwPanel(DisplayPanel::configuredPanel() == DisplayPanelType::Rbw),
      mNeutralCut(St7306::rbwNeutralCut(DisplayPanel::configuredNeutralWhite())),
      mTransfer(St7306::transferFor(mRbwPanel)),
      mDiagnostics(DisplayPanel::configuredDiagnostics()),
      mDiagnosticsIntervalS(DisplayPanel::configuredDiagnosticsInterval())
{
    setObjectName("Fb2SPIThread");
}

// run() releases everything when it ends; this covers a thread that never ran.
Fb2SPIThread::~Fb2SPIThread()
{
    closeFramebuffer();
    releasePanel();
    delete mDiag;
}

int64_t Fb2SPIThread::elapsedMs() const
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - mStarted).count();
}

/* DC and RST are mandatory: any failure fails the acquisition (mTx).
   A line member is set only once the line is requested, so deinitGpio()
   releases exactly what was obtained. TE is optional, with the unchanged
   edge-event / polling / none fallback. Display thread. */
bool Fb2SPIThread::initGpio()
{
#ifdef __ARMEL__
    const char *chipname = "gpiochip0";

    gpio_chip = gpiod_chip_open_by_name(chipname);
    if (!gpio_chip) {
        mTx.fail(St7306::IoOp::GpioChip, errno, 0);
        return false;
    }

    // Request DC and RST as outputs (CS is handled by hardware SPI)
    struct gpiod_line *dc = gpiod_chip_get_line(gpio_chip, PIN_DC);
    if (!dc) {
        mTx.fail(St7306::IoOp::GpioLine, errno, PIN_DC);
        return false;
    }
    if (gpiod_line_request_output(dc, "fb2spi_dc", 0) < 0) {
        mTx.fail(St7306::IoOp::GpioRequest, errno, PIN_DC);
        return false;
    }
    line_dc = dc;
    struct gpiod_line *rst = gpiod_chip_get_line(gpio_chip, PIN_RST);
    if (!rst) {
        mTx.fail(St7306::IoOp::GpioLine, errno, PIN_RST);
        return false;
    }
    if (gpiod_line_request_output(rst, "fb2spi_rst", 1) < 0) {
        mTx.fail(St7306::IoOp::GpioRequest, errno, PIN_RST);
        return false;
    }
    line_rst = rst;

    // Request TE (PE5) for frame sync.
    // First try edge-event mode (zero CPU, needs GPIO interrupt support).
    // Fall back to plain-input polling if that fails (some SoC/pinmux configs
    // don't expose PE5 as an interrupt-capable line).
    QString msg;
    struct gpiod_line *te_line = gpiod_chip_get_line(gpio_chip, PIN_TE);
    if (!te_line) {
        QDebug(&msg) << "TE init: gpiod_chip_get_line(PIN_TE=" << PIN_TE << ") returned null"
                     << "- check that PE5 is not locked to another function in the device tree";
        report(QtWarningMsg, msg);
    } else {
        if (gpiod_line_request_rising_edge_events(te_line, "fb2spi_te") == 0) {
            line_te = te_line;
            QDebug(&msg) << "TE: edge-event mode on PE5 (GPIO" << PIN_TE << ")";
            report(QtDebugMsg, msg);
        } else {
            QDebug(&msg) << "TE: edge-event request failed (errno" << errno << strerror(errno)
                         << ") - trying polling fallback";
            report(QtWarningMsg, msg);
            // Release and re-acquire as a plain input for polling
            te_line = gpiod_chip_get_line(gpio_chip, PIN_TE);
            if (te_line && gpiod_line_request_input(te_line, "fb2spi_te_poll") == 0) {
                line_te_poll = te_line;
                report(QtDebugMsg, QString("TE: polling fallback active on PE5 (GPIO %1)").arg(PIN_TE));
            } else {
                report(QtWarningMsg, "TE: polling fallback also failed - no frame sync available");
            }
        }
    }
#endif
    return true;
}

void Fb2SPIThread::deinitGpio()
{
#ifdef __ARMEL__
    if (line_te) {
        gpiod_line_release(line_te);
        line_te = nullptr;
    }
    if (line_te_poll) {
        gpiod_line_release(line_te_poll);
        line_te_poll = nullptr;
    }
    /* Releasing a gpiod line leaves its direction and level as they are
       (ab5e1cf), so DC and RST stay driven at their last level after this:
       deliberately. They go only to the panel, so they cannot hold anything
       that gates power off, whereas handing RST back as an input would let it
       float low: the ST7306 then resets and clears its display memory,
       wiping the screen white in the middle of shutting down. */
    if (line_dc) {
        gpiod_line_release(line_dc);
        line_dc = nullptr;
    }
    if (line_rst) {
        gpiod_line_release(line_rst);
        line_rst = nullptr;
    }
    if (gpio_chip) {
        gpiod_chip_close(gpio_chip);
        gpio_chip = nullptr;
    }
#endif
}

// Part of the current transaction (mTx): skipped after a failure.
void Fb2SPIThread::setGpio(int pin, int value)
{
    Bus bus{*this};
    if (pin == PIN_DC)
        St7306::setLine(bus, mTx, St7306::PanelLine::Dc, value, PIN_DC);
    else if (pin == PIN_RST)
        St7306::setLine(bus, mTx, St7306::PanelLine::Rst, value, PIN_RST);
    else
        mTx.fail(St7306::IoOp::GpioSet, EINVAL, pin);
}

int Fb2SPIThread::Bus::setLine(St7306::PanelLine line, int level)
{
#ifdef __ARMEL__
    struct gpiod_line *l = line == St7306::PanelLine::Dc ? d.line_dc : d.line_rst;
    if (!l)
        return -ENODEV;
    if (gpiod_line_set_value(l, level) < 0)
        return -(errno ? errno : EIO);
    return 0;
#else
    (void)line;
    (void)level;
    return -ENODEV;
#endif
}

// One SPI_IOC_MESSAGE(1): bytes transferred, or -errno.
long Fb2SPIThread::Bus::write(const uint8_t *data, size_t size)
{
    if (d.fd < 0)
        return -EBADF;
    spi_ioc_transfer tr;
    memset(&tr, 0, sizeof(tr));

    tr.tx_buf = (unsigned long)data;
    tr.rx_buf = 0;
    tr.len = size;
    tr.delay_usecs = spi_delay;
    tr.speed_hz = spi_speed;
    tr.bits_per_word = spi_bits;
    tr.cs_change = 0;  // Keep CS asserted between transfers

    const int ret = ioctl(d.fd, SPI_IOC_MESSAGE(1), &tr);
    const long result = ret < 0 ? -(errno ? errno : EIO) : ret;
    if (d.mDiag)
        d.mDiag->instrument.spiWrite(size, result);
    return result;
}

// SPI mode 0, 8 bits, 33 MHz, unchanged. Any failed ioctl fails mTx.
bool Fb2SPIThread::initSpi()
{
    struct Step { unsigned long request; void *value; };
    const Step steps[] = {
        {SPI_IOC_WR_MODE, &spi_mode}, {SPI_IOC_RD_MODE, &spi_mode},
        {SPI_IOC_WR_BITS_PER_WORD, &spi_bits}, {SPI_IOC_RD_BITS_PER_WORD, &spi_bits},
        {SPI_IOC_WR_MAX_SPEED_HZ, &spi_speed}, {SPI_IOC_RD_MAX_SPEED_HZ, &spi_speed},
    };
    for (size_t i = 0; i < sizeof steps / sizeof steps[0]; ++i) {
        if (ioctl(fd, steps[i].request, steps[i].value) == -1) {
            mTx.fail(St7306::IoOp::SpiConfig, errno, int(i));
            return false;
        }
    }
    report(QtDebugMsg, QString("SPI: mode %1 (hardware CS), %2 bits per word, %3 Hz")
                           .arg(spi_mode).arg(spi_bits).arg(spi_speed));
    return true;
}

void Fb2SPIThread::st7306_write_cmd(uint8_t cmd)
{
    st7306_write_cmd_with_data(cmd, nullptr, 0);
}

// Command with DC low, parameters with DC high; part of the current transaction.
void Fb2SPIThread::st7306_write_cmd_with_data(uint8_t cmd, const uint8_t *data, int len)
{
    Bus bus{*this};
    St7306::writeCommand(bus, mTx, PIN_DC, cmd, data, len);
}

void Fb2SPIThread::st7306_init()
{

    // Hard reset
    setGpio(PIN_RST, 0);
    QThread::msleep(100);
    setGpio(PIN_RST, 1);
    QThread::msleep(100);

    // NVM Load Control
    const uint8_t nvm_data[] = {0x17, 0x02};
    st7306_write_cmd_with_data(ST7306_NVMLOADCTRL, nvm_data, 2);

    // Booster Enable
    const uint8_t boost_data[] = {0x01};
    st7306_write_cmd_with_data(ST7306_BSTEN, boost_data, 1);

    // Gate Voltage Setting (VGH=+16.0V, VGL=-7.0V per ST7306 8.2.10, within LH420NB-F07 16.5V max)
    const uint8_t gate_data[] = {0x10, 0x04};
    st7306_write_cmd_with_data(ST7306_GCTRL, gate_data, 2);

    // VSH Setting (+5.00V)
    const uint8_t vsh_data[] = {0x41, 0x41, 0x41, 0x41};
    st7306_write_cmd_with_data(ST7306_VSHPCTRL, vsh_data, 4);

    // VSL Setting (VSL=+0.50V)
    const uint8_t vsl_data[] = {0x19, 0x19, 0x19, 0x19};
    st7306_write_cmd_with_data(ST7306_VSLPCTRL, vsl_data, 4);

    // VSHN Setting (-3.8V)
    const uint8_t vshn_data[] = {0x41, 0x41, 0x41, 0x41};
    st7306_write_cmd_with_data(ST7306_VSHNCTRL, vshn_data, 4);

    // VSLN Setting (0.5V)
    const uint8_t vsln_data[] = {0x19, 0x19, 0x19, 0x19};
    st7306_write_cmd_with_data(ST7306_VSLNCTRL, vsln_data, 4);

    // Oscillator Setting
    const uint8_t osc_data[] = {0xA6, 0xE9};
    st7306_write_cmd_with_data(ST7306_OSCSET, osc_data, 2);

    // Frame Rate Control (HPM=16Hz, LPM=8Hz)
    const uint8_t fr_data[] = {0x01};
    st7306_write_cmd_with_data(ST7306_FRCTRL, fr_data, 1);

    // Update Period Gate EQ Control in HPM
    const uint8_t hpm_eq[] = {0xE5, 0xF6, 0x05, 0x46, 0x77, 0x77, 0x77, 0x77, 0x76, 0x45};
    st7306_write_cmd_with_data(ST7306_GTUPEQH, hpm_eq, 10);

    // Update Period Gate EQ Control in LPM
    const uint8_t lpm_eq[] = {0x05, 0x46, 0x77, 0x77, 0x77, 0x77, 0x76, 0x45};
    st7306_write_cmd_with_data(ST7306_GTUPEQL, lpm_eq, 8);

    // Gate Timing Control
    const uint8_t gate_timing[] = {0x32, 0x03, 0x1F};
    st7306_write_cmd_with_data(ST7306_GATETIMING, gate_timing, 3);

    // Source EQ Enable
    const uint8_t seq_data[] = {0x13};
    st7306_write_cmd_with_data(ST7306_SOUEQ, seq_data, 1);

    // Duty Setting for 400 lines (100 * 4 = 400)
    const uint8_t duty_data[] = {0x64}; // 100 decimal = 0x64
    st7306_write_cmd_with_data(ST7306_GATESET, duty_data, 1);

    // Sleep out
    st7306_write_cmd(ST7306_SLPOUT);
    QThread::msleep(100);

    // Source Voltage Select
    const uint8_t sv_data[] = {0x00};
    st7306_write_cmd_with_data(ST7306_VSHLSEL, sv_data, 1);

    // Memory Data Access Control
    const uint8_t madctl_data[] = {0xCC};
    st7306_write_cmd_with_data(ST7306_MADCTL, madctl_data, 1);

    // Data Format Select - MONOCHROME MODE
    const uint8_t dtform_data[] = {0x11}; // 4-bit write mode for monochrome
    st7306_write_cmd_with_data(ST7306_DTFORM, dtform_data, 1);

    // Gamma Mode Setting (Mono mode)
    const uint8_t gamma_data[] = {0x20};
    st7306_write_cmd_with_data(ST7306_GAMAMS, gamma_data, 1);

    // Panel Setting (Frame inversion)
    const uint8_t panel_data[] = {0x29};
    st7306_write_cmd_with_data(ST7306_PNLSET, panel_data, 1);

    // Tearing Effect
    const uint8_t te_data[] = {0x00};
    st7306_write_cmd_with_data(ST7306_TEON, te_data, 1);

    // Auto Power Down
    const uint8_t apd_data[] = {0xFF};
    st7306_write_cmd_with_data(ST7306_AUTOPWRCTRL, apd_data, 1);

    // Display ON
    st7306_write_cmd(ST7306_DISPON);

    // Low Power Mode
    //st7306_write_cmd(ST7306_LPM);
    QThread::msleep(120);

}

/* YDP420H003-V3, 4.2" 300x400 red/black/white (ported from BRW 8735d237).
   Values from the module vendor's ST7306 demo (osptek
   display-rlcd-4.2inch-300x400, esp32s3-st7306-spi-demo) and its "HSD 4.2\"
   300x400 BWR" fill-format note: this panel needs higher gate and source
   voltages than the mono one. */
void Fb2SPIThread::st7306_init_rbw()
{

    setGpio(PIN_RST, 0);
    QThread::msleep(100);
    setGpio(PIN_RST, 1);
    QThread::msleep(100);

    const uint8_t nvm_data[] = {0x17, 0x02};
    st7306_write_cmd_with_data(ST7306_NVMLOADCTRL, nvm_data, 2);
    const uint8_t boost_data[] = {0x01};
    st7306_write_cmd_with_data(ST7306_BSTEN, boost_data, 1);

    // VGH +16.0 V, VGL -10.0 V (ST7306 8.2.10, within YDP420H003-V3 16.5 V max; MipFly-approved)
    const uint8_t gate_data[] = {0x10, 0x0A};
    st7306_write_cmd_with_data(ST7306_GCTRL, gate_data, 2);
    // VSHP 4.8 V
    const uint8_t vsh_data[] = {115, 0x3E, 0x3C, 0x3C};
    st7306_write_cmd_with_data(ST7306_VSHPCTRL, vsh_data, 4);
    // VSLP 0.98 V
    const uint8_t vsl_data[] = {0x00, 0x21, 0x23, 0x23};
    st7306_write_cmd_with_data(ST7306_VSLPCTRL, vsl_data, 4);
    // VSHN -3.6 V
    const uint8_t vshn_data[] = {50, 0x5C, 0x5A, 0x5A};
    st7306_write_cmd_with_data(ST7306_VSHNCTRL, vshn_data, 4);
    // VSLN 0.22 V
    const uint8_t vsln_data[] = {50, 0x35, 0x37, 0x37};
    st7306_write_cmd_with_data(ST7306_VSLNCTRL, vsln_data, 4);

    const uint8_t osc_data[] = {0xA6, 0xE9};
    st7306_write_cmd_with_data(ST7306_OSCSET, osc_data, 2);
    /* HPM 16 Hz, LPM 1 Hz. Not the vendor's 32 Hz (0x12): at 32 Hz, and worse
       at 51 Hz, fast moving lines sweep across the red areas of this panel. */
    const uint8_t fr_data[] = {0x02};
    st7306_write_cmd_with_data(ST7306_FRCTRL, fr_data, 1);

    const uint8_t hpm_eq[] = {0xE5, 0xF6, 0x17, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x71};
    st7306_write_cmd_with_data(ST7306_GTUPEQH, hpm_eq, 10);
    const uint8_t lpm_eq[] = {0x05, 0x46, 0x77, 0x77, 0x77, 0x77, 0x76, 0x45};
    st7306_write_cmd_with_data(ST7306_GTUPEQL, lpm_eq, 8);
    const uint8_t gate_timing[] = {0x32, 0x03, 0x1F};
    st7306_write_cmd_with_data(ST7306_GATETIMING, gate_timing, 3);
    const uint8_t seq_data[] = {0x13};
    st7306_write_cmd_with_data(ST7306_SOUEQ, seq_data, 1);
    // 400 lines = 100 * 4
    const uint8_t duty_data[] = {0x64};
    st7306_write_cmd_with_data(ST7306_GATESET, duty_data, 1);

    st7306_write_cmd(ST7306_SLPOUT);
    QThread::msleep(120);

    const uint8_t sv_data[] = {0x00};
    st7306_write_cmd_with_data(ST7306_VSHLSEL, sv_data, 1);
    // MX=1, DO=1, as in the vendor demo
    const uint8_t madctl_data[] = {0x48};
    st7306_write_cmd_with_data(ST7306_MADCTL, madctl_data, 1);
    // 3 writes per 24 bits
    const uint8_t dtform_data[] = {0x11};
    st7306_write_cmd_with_data(ST7306_DTFORM, dtform_data, 1);
    // Mono gamma: the colour comes from the sub-pixel pairs, not grey levels
    const uint8_t gamma_data[] = {0x20};
    st7306_write_cmd_with_data(ST7306_GAMAMS, gamma_data, 1);
    const uint8_t panel_data[] = {0x29};
    st7306_write_cmd_with_data(ST7306_PNLSET, panel_data, 1);
    const uint8_t te_data[] = {0x00};
    st7306_write_cmd_with_data(ST7306_TEON, te_data, 1);
    const uint8_t apd_data[] = {0xFF};
    st7306_write_cmd_with_data(ST7306_AUTOPWRCTRL, apd_data, 1);

    st7306_write_cmd(ST7306_DISPON);
    QThread::msleep(120);

}

/* Orientation lookup table (St7306FramebufferGeometry.h): byte offsets into
   the compact shadow, all checked, with the plan for copying the visible
   rectangle into it (built together, from the same validated geometry, and
   only replaced together). Portrait is the
   identity; landscape (Qt draws 400 wide x 300 tall) is a 90 degree clockwise
   rotation done entirely in the table, the panel keeping its native portrait
   scan order (no MADCTL change). On failure the previous table is kept.
   Display thread only. */
bool Fb2SPIThread::computeLuTable(bool rotate)
{
    St7306::CompactCopy plan;
    const St7306::FbStatus status = St7306::buildCompactShadow(mFbGeometry, rotate, luTable, &plan);
    QString msg;
    if (status != St7306::FbStatus::Ok) {
        QDebug(&msg) << "ST7306: no lookup table for landscape=" << rotate << ":"
                     << St7306::fbStatusName(status);
        report(QtWarningMsg, msg);
        return false;
    }
    mShadowCopy = plan;
    QDebug(&msg) << "Lookup table computed:" << St7306::LutEntries << "entries, landscape=" << rotate;
    report(QtDebugMsg, msg);
    return true;
}

std::atomic<int> Fb2SPIThread::sTeStatus{int(Fb2SPIThread::TeStatus::Unknown)};
std::atomic<uint32_t> Fb2SPIThread::sTeEdges{0};

/* Waits for the next TE rising edge before a frame is sent. While TE works
   this syncs the transfer to the panel's refresh. When TeMissAfter waits in
   a row end without an edge (an open or stuck TE line), each further call
   only paces frames: it waits for whatever remains of TeFallbackPeriodUs
   since the previous call, and any edge seen meanwhile restores TE sync. */
bool Fb2SPIThread::waitForTE()
{
#ifdef __ARMEL__
    if (!line_te && !line_te_poll) {
        // No TE line could be requested: pace on the timer only.
        setTeStatus(TeStatus::NoLine);
        const int64_t waitUs = TeFallbackPeriodUs - (monotonicUs() - mLastTeWaitEndUs);
        if (waitUs > 0) {
            struct timespec s = {0, long(waitUs) * 1000};
            nanosleep(&s, nullptr);
        }
        mLastTeWaitEndUs = monotonicUs();
        return false;
    }
    const bool fallback = mTeMisses >= TeMissAfter;
    int64_t timeoutUs = 200000;
    if (fallback)
        timeoutUs = std::max<int64_t>(0, TeFallbackPeriodUs - (monotonicUs() - mLastTeWaitEndUs));

    bool edge = false;
    if (line_te) {
        // ── Mode 1: kernel edge events (zero CPU) ────────────────────────────
        struct gpiod_line_event event;
        struct timespec zero = {0, 0};
        int stale = 0;
        while (gpiod_line_event_wait(line_te, &zero) == 1) {
            gpiod_line_event_read(line_te, &event);
            ++stale;
        }
        if (fallback && stale > 0) {
            edge = true;    // TE came back since the previous frame
        } else {
            struct timespec timeout = {time_t(timeoutUs / 1000000), long(timeoutUs % 1000000) * 1000};
            if (gpiod_line_event_wait(line_te, &timeout) == 1) {
                gpiod_line_event_read(line_te, &event);
                edge = true;
            }
        }
    } else {
        // ── Mode 2: polling fallback (1 ms granularity) ──────────────────────
        const int timeout_ms = int(timeoutUs / 1000);
        int elapsed = 0;
        // Skip any existing high level (wait for it to go low first), then
        // wait for the rising edge.
        while (gpiod_line_get_value(line_te_poll) == 1 && elapsed < timeout_ms) {
            struct timespec s = {0, 1000000};
            nanosleep(&s, nullptr);
            elapsed++;
        }
        while (gpiod_line_get_value(line_te_poll) == 0 && elapsed < timeout_ms) {
            struct timespec s = {0, 1000000};
            nanosleep(&s, nullptr);
            elapsed++;
        }
        edge = elapsed < timeout_ms;
    }
    mLastTeWaitEndUs = monotonicUs();

    if (edge) {
        if (fallback)
            report(QtWarningMsg, "ST7306: TE frame sync is back; frames follow TE again");
        mTeMisses = 0;
        sTeEdges.fetch_add(1, std::memory_order_relaxed);
        setTeStatus(TeStatus::Present);
        return true;
    }
    if (mTeMisses < TeMissAfter && ++mTeMisses == TeMissAfter) {
        setTeStatus(TeStatus::Missing);
        report(QtWarningMsg, QString("ST7306: no TE frame sync on PE5; pacing frames every %1 ms until it returns")
               .arg(TeFallbackPeriodUs / 1000));
    }
    return false;
#else
    return false;
#endif
}

void Fb2SPIThread::buildFrameBuffer(bool darkTheme)
{
    if (mRbwPanel) {
        buildFrameBufferRbw(darkTheme);
        return;
    }

    // Mono packing (St7306FramePacking.h): unchanged 1 bit/pixel format.
    const uint8_t *shadow = shadow_buffer;
    if (St7306::directPortraitCompatible(mShadowCopy, mLut.built())) {
        St7306::packMonoPortrait(shadow, darkTheme, mFrameRef.buffer());
        return;
    }
    if (St7306::packMonoLandscape(mShadowCopy, mLut.built(), shadow, darkTheme, mFrameRef.buffer()))
        return;
    St7306::packMonoFrame(luTable, [shadow](const unsigned int *entry) {
        pixel_t px;
        memcpy(&px, shadow + *entry, sizeof px);
        return px;
    }, darkTheme, mFrameRef.buffer());
}

/* Red/black/white: 2 bits/pixel, 3-byte cells of 6 columns x 2 rows, read
   through the same orientation lookup table as mono (St7306FramePacking.h). */
void Fb2SPIThread::buildFrameBufferRbw(bool darkTheme)
{
    const uint8_t *shadow = shadow_buffer;
    if (St7306::directPortraitCompatible(mShadowCopy, mLut.built())) {
        St7306::packRbwPortrait(shadow, mChannels, darkTheme, mNeutralCut, mFrameRef.buffer());
        return;
    }
    if (St7306::packRbwLandscape(mShadowCopy, mLut.built(), shadow, mChannels, darkTheme,
                                 mNeutralCut, mFrameRef.buffer()))
        return;
    St7306::packRbwFrame(luTable, [shadow](const unsigned int *entry) {
        pixel_t px;
        memcpy(&px, shadow + *entry, sizeof px);
        return px;
    }, mChannels, darkTheme, mNeutralCut, mFrameRef.buffer());
}

/* mono: columns 18..42; rbw: 600 sub-pixel columns from S61 = 0x05..0x36;
   spidev has a default 4 KB transfer limit: 3750-byte chunks (mono 4, rbw
   8). Stops at the first failed or short transfer (St7306::sendFrame). */
bool Fb2SPIThread::sendFrameToLcd()
{
    Bus bus{*this};
    return St7306::sendFrame(bus, mTx, PIN_DC, mTransfer, mFrameRef.packed());
}

namespace {
// FBIO ioctls on an open framebuffer, for St7306::readFramebuffer.
struct FbIoctls {
    int fd;
    bool getVar(fb_var_screeninfo &v) { return ioctl(fd, FBIOGET_VSCREENINFO, &v) == 0; }
    bool putVar(fb_var_screeninfo &v) { return ioctl(fd, FBIOPUT_VSCREENINFO, &v) == 0; }
    bool getFix(fb_fix_screeninfo &f) { return ioctl(fd, FBIOGET_FSCREENINFO, &f) == 0; }
};
}

/* Opens and maps /dev/fb0 read-only after validating its geometry for the
   given orientation, allocates the shadow copy and builds the lookup table.
   On failure the reason is reported and kept in mFbError, and false is
   returned; nothing in the framebuffer has been read, and
   closeFramebuffer() releases whatever was obtained. Display thread only. */
bool Fb2SPIThread::openFramebuffer(bool landscape)
{
    mFbError = St7306::IoError();
    QString msg;
    mFbFd = open("/dev/fb0", O_RDWR);
    if (mFbFd < 0) {
        mFbError.op = St7306::IoOp::FbOpen;
        mFbError.err = errno;
        QDebug(&msg) << "ST7306: open /dev/fb0 failed:" << strerror(errno);
        report(QtWarningMsg, msg);
        return false;
    }

    FbIoctls ops{mFbFd};
    bool reconfigured = false;
    const St7306::FbStatus status = St7306::readFramebuffer(ops, landscape, vinfo, finfo,
                                                            mFbGeometry, &reconfigured);
    const int savedErrno = errno;
    if (reconfigured) {
        QString set;
        QDebug(&set) << "ST7306: framebuffer set to" << BITS_PER_PIXEL << "bpp colour";
        report(QtDebugMsg, set);
    }
    if (status != St7306::FbStatus::Ok) {
        const St7306::FbGeometry &g = mFbGeometry;
        const bool ioctlFailed = status == St7306::FbStatus::GetVarFailed || status == St7306::FbStatus::PutVarFailed ||
                                 status == St7306::FbStatus::GetFixFailed;
        mFbError.op = ioctlFailed ? St7306::IoOp::FbIoctl : St7306::IoOp::FbGeometry;
        mFbError.err = ioctlFailed ? savedErrno : EINVAL;
        mFbError.detail = int(status);
        if (ioctlFailed)
            QDebug(&msg) << "ST7306: framebuffer rejected:" << St7306::fbStatusName(status)
                         << strerror(savedErrno);
        else
            QDebug(&msg) << "ST7306: framebuffer rejected:" << St7306::fbStatusName(status)
                       << "| visible" << g.xres << "x" << g.yres << "virtual" << g.xresVirtual << "x" << g.yresVirtual
                       << "offset" << g.xoffset << g.yoffset << "|" << g.bitsPerPixel << "bpp grayscale" << g.grayscale
                       << "| rgb offsets" << g.redOffset << g.greenOffset << g.blueOffset
                       << "lengths" << g.redLength << g.greenLength << g.blueLength
                       << "| line_length" << g.lineLength << "smem_len" << g.memLength
                       << "| landscape" << landscape;
        report(QtWarningMsg, msg);
        return false;
    }

    const size_t length = size_t(St7306::fbMapLength(mFbGeometry));
    void *map = mmap(nullptr, length, PROT_READ, MAP_SHARED, mFbFd, (off_t)0);
    if (map == MAP_FAILED) {
        mFbError.op = St7306::IoOp::FbMap;
        mFbError.err = errno;
        mFbError.expected = long(length);
        QDebug(&msg) << "ST7306: mmap of" << (qulonglong)length << "framebuffer bytes failed:" << strerror(errno);
        report(QtWarningMsg, msg);
        return false;
    }
    mFbMap = static_cast<uint8_t *>(map);
    mFbLength = length;

    // Compact shadow (visible rectangle only), allocated once for the session
    // and used by both orientations: the LUT offsets are valid in it.
    shadow_buffer = new (std::nothrow) uint8_t[St7306::CompactShadowBytes];
    if (!shadow_buffer) {
        mFbError.op = St7306::IoOp::ShadowAlloc;
        mFbError.err = ENOMEM;
        mFbError.expected = long(St7306::CompactShadowBytes);
        return false;
    }

    // Channel order comes from the framebuffer, not a fixed RGB layout
    // (validated: 8-bit R, G, B in bytes 0..2).
    mChannels.red = vinfo.red.offset;
    mChannels.green = vinfo.green.offset;
    mChannels.blue = vinfo.blue.offset;

    // New framebuffer geometry and channels: what the panel shows is no longer certain.
    mFrameRef.invalidate();
    mPackingCache.invalidate();

    // Lookup table for the start-up orientation, validated above.
    if (!computeLuTable(landscape)) {
        mFbError.op = St7306::IoOp::Lut;
        mFbError.err = EINVAL;
        return false;
    }
    mLut = St7306::LutOrientation(landscape);

    QDebug(&msg) << "ST7306: framebuffer" << vinfo.xres << "x" << vinfo.yres << "at" << vinfo.bits_per_pixel
                 << "bpp, stride" << finfo.line_length << "bytes, mapped" << (qulonglong)length
                 << "bytes, shadow" << St7306::CompactShadowBytes << "bytes; display 300x400" << (mRbwPanel ? "red/black/white" : "mono");
    report(QtDebugMsg, msg);
    return true;
}

// Releases what openFramebuffer() obtained; idempotent.
void Fb2SPIThread::closeFramebuffer()
{
    mPackingCache.invalidate();
    delete[] shadow_buffer;
    shadow_buffer = nullptr;
    if (mFbMap) {
        if (munmap(mFbMap, mFbLength) < 0)
            perror("munmap");
        mFbMap = nullptr;
        mFbLength = 0;
    }
    if (mFbFd >= 0) {
        if (close(mFbFd) < 0)
            perror("close");
        mFbFd = -1;
    }
}

// ── Display session hooks (St7306::runDisplaySession), display thread ──────

// SPI device and configuration, DC/RST (TE optional). mTx holds a failure.
bool Fb2SPIThread::acquirePanel()
{
    mTx.reset();
    fd = open("/dev/spidev0.0", O_RDWR);
    if (fd < 0) {
        mTx.fail(St7306::IoOp::SpiOpen, errno, 0);
        return false;
    }
    return initGpio() && initSpi();
}

// Hardware reset and the init sequence of the configured profile only.
bool Fb2SPIThread::initPanel()
{
    mTx.reset();
    mFrameRef.invalidate();
    mPackingCache.invalidate();  // reset/init: repack and send the next frame complete
    if (mRbwPanel)
        st7306_init_rbw();
    else
        st7306_init();
    return mTx.ok();
}

// Closes the SPI device and releases the GPIO lines; idempotent.
void Fb2SPIThread::releasePanel()
{
    mFrameRef.invalidate();
    mPackingCache.invalidate();
    if (fd >= 0) {
        close(fd);
        fd = -1;
    }
    deinitGpio();
}

/* One frame: orientation, snapshot + build, then (St7306::presentFrame) either
   suppress it - the packed frame is exactly what the panel already shows and
   the forced-refresh interval has not elapsed: no TE wait, no SPI - or wait
   for the TE edge and send the pre-built frame. Failed (mTx) when the transfer
   failed: the frame is abandoned and the next one is sent complete. */
St7306::FrameResult Fb2SPIThread::renderFrame(const St7306::FrameState &state)
{
    St7306::DisplayInstrument *const di = mDiag ? &mDiag->instrument : nullptr;
    St7306::PresentTimes pt;
    pt.start = di ? monotonicUs() : 0;

    if (mLut.needsBuild(state.landscape)) {
        const bool ok = computeLuTable(state.landscape);
        if (ok)
            mLut.succeeded(state.landscape);
        else
            mLut.failed(state.landscape);   // keep the previous orientation
        mFrameRef.invalidate();
        mPackingCache.invalidate();  // rebuilt or rejected: re-establish source/cache correspondence
        if (di)
            di->lutRebuilt(uint64_t(monotonicUs() - pt.start), ok);
    }

    pt.afterLut = di ? monotonicUs() : 0;
    const St7306::SourceCapture capture = mPackingCache.capture(mShadowCopy, mFbMap, shadow_buffer);
    pt.sourceCompared = capture.compared;
    pt.sourceUnchanged = capture.unchanged;
    pt.afterCopy = di ? monotonicUs() : 0;
    St7306::PackingContext packing;
    packing.rbw = mRbwPanel;
    packing.landscape = mLut.built();
    packing.darkTheme = state.darkTheme;
    packing.channels = mChannels;
    packing.neutralCut = mNeutralCut;
    pt.packingExecuted = mPackingCache.prepare(packing, mFrameRef.buffer(), size_t(mTransfer.frameBytes),
                                               [this, &state] { buildFrameBuffer(state.darkTheme); });

    // Effective orientation and theme: a frame is only comparable within the same ones.
    const uint32_t context = (mLut.built() ? 1u : 0u) | (state.darkTheme ? 2u : 0u);

    struct Path {
        Fb2SPIThread &d;
        int64_t nowUs() { return monotonicUs(); }
        bool waitForTE()
        {
            const bool gotTe = d.waitForTE();
            // In timer fallback a missing edge is expected; waitForTE() reports the change once.
            const Fb2SPIThread::TeStatus te = Fb2SPIThread::teStatus();
            if (!gotTe && te != Fb2SPIThread::TeStatus::Missing && te != Fb2SPIThread::TeStatus::NoLine) {
                // TE timeouts: the first is reported, then at most one summary a minute.
                if (const uint32_t n = d.mTeTimeouts.note(d.elapsedMs()))
                    d.report(QtWarningMsg, QString("ST7306: TE signal not seen (%1 x 200 ms timeout)").arg(n));
            }
            return gotTe;
        }
        bool send()
        {
            d.mTx.reset();
            return d.sendFrameToLcd();
        }
        void publish() { d.diagPublish("interval", false); }
    } path{*this};

    return St7306::presentFrame(path, mFrameRef, context, size_t(mTransfer.frameBytes), di, pt);
}

void Fb2SPIThread::run()
{
    mStarted = std::chrono::steady_clock::now();

    /* Diagnostics first, while this thread is still SCHED_OTHER: the
       publisher thread it starts must not inherit SCHED_FIFO. The start
       snapshot replaces any file left by an earlier process. */
    if (mDiagnostics && !mDiag) {
        St7306::StatsHeader h;
        h.rbw = mRbwPanel;
        h.pid = int(getpid());
        h.displayTid = int(syscall(SYS_gettid));
        h.processStartMs = monotonicUs() / 1000;
        h.processStartTicks = St7306::readProcessStartTicks();
        h.intervalS = mDiagnosticsIntervalS;
        h.spiRequestedHz = spi_speed;
        h.spiMode = spi_mode;
        h.spiBits = spi_bits;
        h.transfer = mTransfer;
        mDiag = new (std::nothrow) Diagnostics(h, monotonicUs());
        if (mDiag)
            diagPublish("start", false);
        else
            report(QtWarningMsg, "ST7306: diagnostics disabled: out of memory");
    }

#ifdef __ARMEL__
    // Minimise OS wakeup latency after the TE edge so the SPI send starts
    // as close to the blanking window as possible.
    struct sched_param sp = {};
    sp.sched_priority = sched_get_priority_max(SCHED_FIFO);
    if (pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp) < 0)
        report(QtWarningMsg, "Could not set SCHED_FIFO priority (needs CAP_SYS_NICE / root)");
    else
        report(QtDebugMsg, QString("Realtime scheduling set (SCHED_FIFO priority %1)").arg(sp.sched_priority));
#endif

    /* Framebuffer first (orientation at start-up; later changes are picked
       up frame by frame). Its failures are configuration faults, not
       transient: the display is unavailable, the panel is left untouched. */
    if (!openFramebuffer(mSync.state().landscape)) {
        mStatus.recordFailure(mFbError);
        if (mStatus.set(St7306::DisplayState::Unavailable))
            report(QtWarningMsg, QString::fromStdString(
                "ST7306: display unavailable: " + St7306::describe(mFbError) +
                ". Display output stopped until VarioQt restarts; other functions continue."));
        closeFramebuffer();
        if (mDiag) {
            mDiag->instrument.failure(mFbError);
            diagPublish("unavailable", true);    // written before this thread exits
            diagStop();
        }
        return;
    }
    if (mDiag) {
        St7306::StatsHeader &h = mDiag->instrument.header();
        h.fbXres = vinfo.xres;
        h.fbYres = vinfo.yres;
        h.fbXresVirtual = vinfo.xres_virtual;
        h.fbYresVirtual = vinfo.yres_virtual;
        h.fbLineLength = finfo.line_length;
        h.fbBpp = vinfo.bits_per_pixel;
        h.fbMapBytes = mFbLength;
    }

    // Diagnostics view of the session (records only; null when disabled).
    struct Observer {
        Fb2SPIThread &d;
        void stateChanged(St7306::DisplayState from, St7306::DisplayState to)
        {
            if (!d.mDiag)
                return;
            d.mDiag->instrument.stateChanged(from, to, monotonicUs());
            if (to != St7306::DisplayState::Unavailable)   // unavailable: final snapshot below
                d.diagPublish("state", false);
        }
        void beforeAttempt() { if (d.mDiag) d.mDiag->attemptStartUs = monotonicUs(); }
        void afterAttempt(bool recovering, bool ok)
        {
            if (d.mDiag)
                d.mDiag->instrument.bringUpAttempt(recovering, ok, uint64_t(monotonicUs() - d.mDiag->attemptStartUs));
        }
        void failure(const St7306::IoError &e) { if (d.mDiag) d.mDiag->instrument.failure(e); }
        void frameFailure(int consecutive) { if (d.mDiag) d.mDiag->instrument.frameFailure(consecutive); }
        void frameSucceeded() { if (d.mDiag) d.mDiag->instrument.frameSucceeded(); }
    } observer{*this};

    // The session's view of this driver.
    struct Session {
        Fb2SPIThread &d;
        bool acquire() { return d.acquirePanel(); }
        bool initPanel() { return d.initPanel(); }
        void release() { d.releasePanel(); }
        St7306::FrameResult frame(const St7306::FrameState &state)
        {
            if (d.done) {                  // StoppableThread::stop() called directly
                d.mSync.requestStop();
                return St7306::FrameResult::Suppressed;   // nothing is sent at shutdown
            }
            return d.renderFrame(state);
        }
        St7306::IoError error() const { return d.mTx.error(); }
    } session{*this};

    /* Panel bring-up, then one frame per forceUpdate() or every 100 ms (base
       10 Hz) until stop(), with bounded recovery (St7306DisplayRecovery.h).
       Returns with the SPI device closed and the GPIO lines released; DC and
       RST keep their level (deinitGpio()). Nothing is sent to the panel at
       exit: the last image stays. */
    St7306::runDisplaySession(session, mSync, mStatus, St7306::RecoveryLimits(), std::chrono::milliseconds(100),
                              [this]() { return elapsedMs(); },
                              [this](bool warning, const std::string &text) {
                                  report(warning ? QtWarningMsg : QtDebugMsg, QString::fromStdString(text));
                              },
                              observer);

    closeFramebuffer();
    if (mDiag) {
        // Terminal snapshot, written before this thread exits.
        const bool unavailable = mStatus.state() == St7306::DisplayState::Unavailable;
        diagPublish(unavailable ? "unavailable" : "stop", true);
        diagStop();
    }
}

void Fb2SPIThread::forceUpdate()
{
    mSync.requestUpdate();
}

void Fb2SPIThread::stop()
{
    StoppableThread::stop();
    mStatus.setStopping();
    mSync.requestStop();
}

void Fb2SPIThread::setDarkTheme(bool dark)
{
    mSync.setDarkTheme(dark);
}

// Picked up by run() at the next frame, which this wakes.
void Fb2SPIThread::setLandscapeMode(bool landscapeActive)
{
    mSync.setLandscape(landscapeActive);
}

void Fb2SPIThread::report(QtMsgType type, const QString &text)
{
    mReporter.post(type, text);
}
