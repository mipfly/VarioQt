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

#include <QtDebug>
#include <iostream>
#include <fstream>
#include <cstdio>
#include <cstring>
#include <cerrno>
#include <new>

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
static uint32_t spi_speed = 33000000; // 33 MHz
static uint16_t spi_delay = 0;

const int Fb2SPIThread::HEIGHT;
const int Fb2SPIThread::WIDTH;

static void pabort(const char *s)
{
    perror(s);
    abort();
}

Fb2SPIThread::Fb2SPIThread()
{
    setObjectName("Fb2SPIThread");
    mDarkTheme = false;
    mLandscapeMode = false;
    mNeedLutRecompute = false;
    mFbp = nullptr;

    // Initialize GPIO
    gpio_chip = nullptr;
    line_dc = nullptr;
    line_rst = nullptr;
    line_te = nullptr;
    line_te_poll = nullptr;

    shadow_buffer = nullptr;  // allocated in run() once stride is known

    // Open SPI device
    fd = open("/dev/spidev0.0", O_RDWR);
    if (fd < 0) {
        pabort("Failed to open SPI device");
    }

    // Panel variant: one setting shared with Ui/Utils/DisplayColors.h.
    mRbwPanel = DisplayPanel::configuredPanel() == DisplayPanelType::Rbw;
    mNeutralCut = St7306::rbwNeutralCut(DisplayPanel::configuredNeutralWhite());
    mTransfer = St7306::transferFor(mRbwPanel);

    initGpio();
    initSpi();
    if (mRbwPanel)
        st7306_init_rbw();
    else
        st7306_init();

#ifdef FB_TO_UDP
    initUdp();
#endif
}

Fb2SPIThread::~Fb2SPIThread()
{
    if (fd >= 0) {
        close(fd);
    }

    delete[] shadow_buffer;

    deinitGpio();

#ifdef FB_TO_UDP
    if (udp_socket >= 0) {
        close(udp_socket);
    }
#endif
}

#ifdef FB_TO_UDP
void Fb2SPIThread::initUdp()
{
    udp_socket = socket(AF_INET, SOCK_DGRAM, 0);
    if (udp_socket < 0) {
        qWarning() << "Failed to create UDP socket";
        return;
    }

    memset(&udp_client_addr, 0, sizeof(udp_client_addr));
    udp_client_addr.sin_family = AF_INET;
    udp_client_addr.sin_port = htons(UDP_PORT);
    udp_client_addr.sin_addr.s_addr = inet_addr("127.0.0.1"); // localhost by default

    client_connected = false;
    qDebug() << "UDP streaming initialized on port" << UDP_PORT;
}

void Fb2SPIThread::sendFramebufferUdp()
{
    if (udp_socket < 0 || !client_connected) {
        return;
    }

    // Send the shadow buffer via UDP
    const size_t chunk_size = 8192;
    const size_t total_size = DISPLAY_WIDTH * DISPLAY_HEIGHT * 4;

    for (size_t offset = 0; offset < total_size; offset += chunk_size) {
        size_t send_size = std::min(chunk_size, total_size - offset);
        sendto(udp_socket, shadow_buffer + offset, send_size, 0,
               (struct sockaddr*)&udp_client_addr, sizeof(udp_client_addr));
    }
}
#endif

void Fb2SPIThread::initGpio()
{
#ifdef __ARMEL__
    const char *chipname = "gpiochip0";

    gpio_chip = gpiod_chip_open_by_name(chipname);
    if (!gpio_chip) {
        qWarning() << "Failed to open GPIO chip";
        return;
    }

    // Request GPIO lines (only DC and RST, CS is handled by hardware SPI)
    line_dc = gpiod_chip_get_line(gpio_chip, PIN_DC);
    line_rst = gpiod_chip_get_line(gpio_chip, PIN_RST);

    if (!line_dc || !line_rst) {
        qWarning() << "Failed to get GPIO lines";
        return;
    }

    // Request DC and RST as outputs
    if (gpiod_line_request_output(line_dc, "fb2spi_dc", 0) < 0 ||
        gpiod_line_request_output(line_rst, "fb2spi_rst", 1) < 0) {
        qWarning() << "Failed to request GPIO lines as outputs";
        return;
    }

    // Request TE (PE5) for frame sync.
    // First try edge-event mode (zero CPU, needs GPIO interrupt support).
    // Fall back to plain-input polling if that fails (some SoC/pinmux configs
    // don't expose PE5 as an interrupt-capable line).
    struct gpiod_line *te_line = gpiod_chip_get_line(gpio_chip, PIN_TE);
    if (!te_line) {
        qWarning() << "TE init: gpiod_chip_get_line(PIN_TE=" << PIN_TE << ") returned null"
                   << "- check that PE5 is not locked to another function in the device tree";
    } else {
        if (gpiod_line_request_rising_edge_events(te_line, "fb2spi_te") == 0) {
            line_te = te_line;
            qDebug() << "TE: edge-event mode on PE5 (GPIO" << PIN_TE << ")";
        } else {
            qWarning() << "TE: edge-event request failed (errno" << errno << strerror(errno)
                       << ") - trying polling fallback";
            // Release and re-acquire as a plain input for polling
            te_line = gpiod_chip_get_line(gpio_chip, PIN_TE);
            if (te_line && gpiod_line_request_input(te_line, "fb2spi_te_poll") == 0) {
                line_te_poll = te_line;
                qDebug() << "TE: polling fallback active on PE5 (GPIO" << PIN_TE << ")";
            } else {
                qWarning() << "TE: polling fallback also failed - no frame sync available";
            }
        }
    }

    qDebug() << "GPIO initialized: DC=PE0 (GPIO" << PIN_DC << "), RST=PE4 (GPIO" << PIN_RST << "), TE=PE5 (GPIO" << PIN_TE << ")";
#endif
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
    /* DC and RST are deliberately left driven. They go only to the panel, so
       they cannot hold anything that gates power off, and handing RST back as an
       input lets it float low: the ST7306 then resets and clears its display
       memory, wiping the screen white in the middle of shutting down. */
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

void Fb2SPIThread::setGpio(int pin, int value)
{
    struct gpiod_line *line = nullptr;

    if (pin == PIN_DC) line = line_dc;
    else if (pin == PIN_RST) line = line_rst;

#ifdef __ARMEL__
    if (line) {
        gpiod_line_set_value(line, value);
    }
#endif
}

void Fb2SPIThread::initSpi()
{
    qDebug() << "Initializing SPI with hardware CS";

    int ret = ioctl(fd, SPI_IOC_WR_MODE, &spi_mode);
    if (ret == -1)
        pabort("can't set spi mode");

    ret = ioctl(fd, SPI_IOC_RD_MODE, &spi_mode);
    if (ret == -1)
        pabort("can't get spi mode");

    ret = ioctl(fd, SPI_IOC_WR_BITS_PER_WORD, &spi_bits);
    if (ret == -1)
        pabort("can't set bits per word");

    ret = ioctl(fd, SPI_IOC_RD_BITS_PER_WORD, &spi_bits);
    if (ret == -1)
        pabort("can't get bits per word");

    ret = ioctl(fd, SPI_IOC_WR_MAX_SPEED_HZ, &spi_speed);
    if (ret == -1)
        pabort("can't set max speed hz");

    ret = ioctl(fd, SPI_IOC_RD_MAX_SPEED_HZ, &spi_speed);
    if (ret == -1)
        pabort("can't get max speed hz");

    qDebug() << "SPI mode:" << spi_mode << "(hardware CS)";
    qDebug() << "Bits per word:" << spi_bits;
    qDebug() << "Max speed:" << spi_speed << "Hz (" << spi_speed/1000 << "KHz)";
}

void Fb2SPIThread::writeSpi(const uint8_t *data, size_t size)
{
    spi_ioc_transfer tr;
    memset(&tr, 0, sizeof(tr));

    tr.tx_buf = (unsigned long)data;
    tr.rx_buf = 0;
    tr.len = size;
    tr.delay_usecs = spi_delay;
    tr.speed_hz = spi_speed;
    tr.bits_per_word = spi_bits;
    tr.cs_change = 0;  // Keep CS asserted between transfers

    int ret = ioctl(fd, SPI_IOC_MESSAGE(1), &tr);
    if (ret < 1) {
        pabort("can't send spi message");
    }
}

void Fb2SPIThread::st7306_write_cmd(uint8_t cmd)
{
    st7306_write_cmd_with_data(cmd, nullptr, 0);
}

void Fb2SPIThread::st7306_write_cmd_with_data(uint8_t cmd, const uint8_t *data, int len)
{
    // Send command (DC low)
    setGpio(PIN_DC, 0);
    writeSpi(&cmd, 1);

    // Send data if any (DC high)
    if (len > 0 && data != nullptr) {
        setGpio(PIN_DC, 1);
        writeSpi(data, len);
    }
}

void Fb2SPIThread::st7306_init()
{
    qDebug() << "Starting ST7306 initialization (monochrome 300x400)";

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

    // Gate Voltage Setting (VGH=12V, VGL=-5V)
    const uint8_t gate_data[] = {0x11, 0x04};
    st7306_write_cmd_with_data(ST7306_GCTRL, gate_data, 2);

    // VSH Setting
    const uint8_t vsh_data[] = {0x41, 0x41, 0x41, 0x41};
    st7306_write_cmd_with_data(ST7306_VSHPCTRL, vsh_data, 4);

    // VSL Setting (VSL=0)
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

    qDebug() << "ST7306 initialization complete";
}

/* YDP420H003-V3, 4.2" 300x400 red/black/white (ported from BRW 8735d237).
   Values from the module vendor's ST7306 demo (osptek
   display-rlcd-4.2inch-300x400, esp32s3-st7306-spi-demo) and its "HSD 4.2\"
   300x400 BWR" fill-format note: this panel needs higher gate and source
   voltages than the mono one. */
void Fb2SPIThread::st7306_init_rbw()
{
    qDebug() << "Starting ST7306 initialization (red/black/white 300x400)";

    setGpio(PIN_RST, 0);
    QThread::msleep(100);
    setGpio(PIN_RST, 1);
    QThread::msleep(100);

    const uint8_t nvm_data[] = {0x17, 0x02};
    st7306_write_cmd_with_data(ST7306_NVMLOADCTRL, nvm_data, 2);
    const uint8_t boost_data[] = {0x01};
    st7306_write_cmd_with_data(ST7306_BSTEN, boost_data, 1);

    // VGH 17 V, VGL -10 V
    const uint8_t gate_data[] = {0x12, 0x0A};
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
    // HPM 32 Hz, LPM 1 Hz
    const uint8_t fr_data[] = {0x12};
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

    qDebug() << "ST7306 RBW initialization complete";
}

/* Orientation lookup table (St7306FramebufferGeometry.h): byte offsets into
   the shadow copy, all checked against the mapped length. Portrait is the
   identity; landscape (Qt draws 400 wide x 300 tall) is a 90 degree clockwise
   rotation done entirely in the table, the panel keeping its native portrait
   scan order (no MADCTL change). On failure the previous table is kept. */
bool Fb2SPIThread::computeLuTable(bool rotate)
{
    const St7306::FbStatus status = St7306::buildLut(mFbGeometry, rotate, luTable);
    if (status != St7306::FbStatus::Ok) {
        qWarning() << "ST7306: no lookup table for landscape=" << rotate << ":"
                   << St7306::fbStatusName(status);
        return false;
    }
    qDebug() << "Lookup table computed:" << St7306::LutEntries << "entries, landscape=" << rotate;
    return true;
}

bool Fb2SPIThread::waitForTE()
{
#ifdef __ARMEL__
    // ── Mode 1: kernel edge events (zero CPU) ────────────────────────────────
    if (line_te) {
        struct gpiod_line_event event;
        struct timespec zero = {0, 0};
        int stale = 0;
        while (gpiod_line_event_wait(line_te, &zero) == 1) {
            gpiod_line_event_read(line_te, &event);
            stale++;
        }
        if (stale > 0)
            qDebug() << "waitForTE: drained" << stale << "stale events";

        struct timespec timeout = {0, 200000000};
        if (gpiod_line_event_wait(line_te, &timeout) == 1) {
            gpiod_line_event_read(line_te, &event);
            return true;
        }
        qWarning() << "waitForTE: 200 ms timeout — TE signal not seen";
        return false;
    }

    // ── Mode 2: polling fallback (1 ms granularity) ──────────────────────────
    if (line_te_poll) {
        // Wait up to 200 ms for a low→high transition
        const int timeout_ms = 200;
        int elapsed = 0;

        // Skip any existing high level (wait for it to go low first)
        while (gpiod_line_get_value(line_te_poll) == 1 && elapsed < timeout_ms) {
            struct timespec s = {0, 1000000};
            nanosleep(&s, nullptr);
            elapsed++;
        }
        // Now wait for the rising edge
        while (gpiod_line_get_value(line_te_poll) == 0 && elapsed < timeout_ms) {
            struct timespec s = {0, 1000000};
            nanosleep(&s, nullptr);
            elapsed++;
        }
        if (elapsed < timeout_ms)
            return true;

        qWarning() << "waitForTE (poll): 200 ms timeout — TE signal not seen";
        return false;
    }
#endif
    // ── No TE available ───────────────────────────────────────────────────────
    return false;
}

void Fb2SPIThread::buildFrameBuffer()
{
    if (mRbwPanel) {
        buildFrameBufferRbw();
        return;
    }

    // Mono packing (St7306FramePacking.h): unchanged 1 bit/pixel format.
    const uint8_t *shadow = shadow_buffer;
    St7306::packMonoFrame(luTable, [shadow](const unsigned int *entry) {
        pixel_t px;
        memcpy(&px, shadow + *entry, sizeof px);
        return px;
    }, mDarkTheme, mFrameBuffer);
}

/* Red/black/white: 2 bits/pixel, 3-byte cells of 6 columns x 2 rows, read
   through the same orientation lookup table as mono (St7306FramePacking.h). */
void Fb2SPIThread::buildFrameBufferRbw()
{
    const uint8_t *shadow = shadow_buffer;
    St7306::packRbwFrame(luTable, [shadow](const unsigned int *entry) {
        pixel_t px;
        memcpy(&px, shadow + *entry, sizeof px);
        return px;
    }, mChannels, mDarkTheme, mNeutralCut, mFrameBuffer);
}

void Fb2SPIThread::sendFrameToLcd()
{
    // mono: columns 18..42; rbw: 600 sub-pixel columns from S61 = 0x05..0x36
    const uint8_t X_MEM_WIDTH = mTransfer.columnCount;
    const uint8_t X_MEM_Start = mTransfer.columnStart;
    const uint8_t Y_MEM_WIDTH = mTransfer.rowCount;
    const uint8_t Y_MEM_Start = mTransfer.rowStart;

    const uint8_t caset_data[] = {X_MEM_Start, (uint8_t)(X_MEM_Start + X_MEM_WIDTH - 1)};
    st7306_write_cmd_with_data(ST7306_CASET, caset_data, 2);

    const uint8_t raset_data[] = {Y_MEM_Start, (uint8_t)(Y_MEM_Start + Y_MEM_WIDTH - 1)};
    st7306_write_cmd_with_data(ST7306_RASET, raset_data, 2);

    st7306_write_cmd(ST7306_RAMWR);

    setGpio(PIN_DC, 1);

    // spidev has a default 4 KB transfer limit; stay under it with 3750-byte chunks
    // (mono 15000 bytes = 4 chunks, rbw 30000 bytes = 8 chunks)
    const int chunk_size = mTransfer.chunkBytes;
    for (int chunk = 0; chunk < mTransfer.chunks; chunk++)
        writeSpi(mFrameBuffer + chunk * chunk_size, chunk_size);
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
   current orientation. On failure everything is released, the reason is
   logged and false is returned; nothing in the framebuffer has been read. */
bool Fb2SPIThread::openFramebuffer(int &fbFd, uint8_t *&fbp, size_t &mapLength)
{
    fbFd = -1;
    fbp = nullptr;
    mapLength = 0;

    const int fdFb = open("/dev/fb0", O_RDWR);
    if (fdFb < 0) {
        qWarning() << "ST7306: open /dev/fb0 failed:" << strerror(errno);
        return false;
    }

    FbIoctls ops{fdFb};
    bool reconfigured = false;
    const St7306::FbStatus status = St7306::readFramebuffer(ops, mLandscapeMode, vinfo, finfo,
                                                            mFbGeometry, &reconfigured);
    const int savedErrno = errno;
    if (reconfigured)
        qDebug() << "ST7306: framebuffer set to" << BITS_PER_PIXEL << "bpp colour";
    if (status != St7306::FbStatus::Ok) {
        const St7306::FbGeometry &g = mFbGeometry;
        if (status == St7306::FbStatus::GetVarFailed || status == St7306::FbStatus::PutVarFailed ||
            status == St7306::FbStatus::GetFixFailed)
            qWarning() << "ST7306: framebuffer rejected:" << St7306::fbStatusName(status)
                       << strerror(savedErrno);
        else
            qWarning() << "ST7306: framebuffer rejected:" << St7306::fbStatusName(status)
                       << "| visible" << g.xres << "x" << g.yres << "virtual" << g.xresVirtual << "x" << g.yresVirtual
                       << "offset" << g.xoffset << g.yoffset << "|" << g.bitsPerPixel << "bpp grayscale" << g.grayscale
                       << "| rgb offsets" << g.redOffset << g.greenOffset << g.blueOffset
                       << "lengths" << g.redLength << g.greenLength << g.blueLength
                       << "| line_length" << g.lineLength << "smem_len" << g.memLength
                       << "| landscape" << mLandscapeMode;
        close(fdFb);
        return false;
    }

    const size_t length = size_t(St7306::fbMapLength(mFbGeometry));
    void *map = mmap(nullptr, length, PROT_READ, MAP_SHARED, fdFb, (off_t)0);
    if (map == MAP_FAILED) {
        qWarning() << "ST7306: mmap of" << (qulonglong)length << "framebuffer bytes failed:" << strerror(errno);
        close(fdFb);
        return false;
    }

    fbFd = fdFb;
    fbp = static_cast<uint8_t *>(map);
    mapLength = length;
    return true;
}

void Fb2SPIThread::run()
{
    int fb_fd = -1;

#ifdef __ARMEL__
    // Minimise OS wakeup latency after the TE edge so the SPI send starts
    // as close to the blanking window as possible.
    struct sched_param sp = {};
    sp.sched_priority = sched_get_priority_max(SCHED_FIFO);
    if (pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp) < 0)
        qWarning() << "Could not set SCHED_FIFO priority (needs CAP_SYS_NICE / root)";
    else
        qDebug() << "Realtime scheduling set (SCHED_FIFO priority" << sp.sched_priority << ")";
#endif

    qDebug() << "ST7306 SPI thread started";

    // Framebuffer setup: geometry validated before anything is mapped or read.
    uint8_t *fbp = nullptr;
    size_t screensize = 0;
    if (!openFramebuffer(fb_fd, fbp, screensize)) {
        qWarning() << "ST7306: framebuffer unavailable, display output stopped";
        return;
    }

    // Shadow buffer of the mapped length: LUT offsets are valid in both.
    shadow_buffer = new (std::nothrow) uint8_t[screensize];
    if (!shadow_buffer) {
        qWarning() << "ST7306: cannot allocate the" << (qulonglong)screensize
                   << "byte framebuffer shadow, display output stopped";
        munmap(fbp, screensize);
        close(fb_fd);
        return;
    }

    // Store for access by setLandscapeMode() (called from another thread)
    mFbp = fbp;

    qDebug() << "Framebuffer stride:" << finfo.line_length << "bytes/row, screensize:" << (qulonglong)screensize;

    qDebug() << "Framebuffer:" << vinfo.xres << "x" << vinfo.yres
             << "at" << vinfo.bits_per_pixel << "bpp";
    qDebug() << "Display: 300x400" << (mRbwPanel ? "red/black/white" : "mono");
    // Channel order comes from the framebuffer, not a fixed RGB layout
    // (validated: 8-bit R, G, B in bytes 0..2).
    mChannels.red = vinfo.red.offset;
    mChannels.green = vinfo.green.offset;
    mChannels.blue = vinfo.blue.offset;

    // Compute lookup table once (respects current landscape mode); the
    // orientation was validated by openFramebuffer().
    if (!computeLuTable(mLandscapeMode)) {
        qWarning() << "ST7306: display output stopped";
        delete[] shadow_buffer;
        shadow_buffer = nullptr;
        mFbp = nullptr;
        munmap(fbp, screensize);
        close(fb_fd);
        return;
    }

    // Send the initial framebuffer contents immediately on startup
    memcpy(shadow_buffer, fbp, screensize);
    buildFrameBuffer();
    bool framePending = true;

    using clock = std::chrono::high_resolution_clock;
    using us    = std::chrono::microseconds;

    int  frameCount = 0;
    int  teTimeouts = 0;
    long sumSendUs  = 0;
    long sumBuildUs = 0;
    auto periodStart = clock::now();

    while (!done) {
        // ── LUT recompute (landscape mode change) ────────────────────────────
        if (mNeedLutRecompute.exchange(false)) {
            qDebug() << "LUT recompute triggered, landscape=" << mLandscapeMode;
            computeLuTable(mLandscapeMode);   // keeps the previous table if invalid
            memcpy(shadow_buffer, fbp, screensize);
            buildFrameBuffer();
            framePending = true;
        }

        // ── Wait up to 100 ms (base 10 Hz) or wake early on forceUpdate() ───
        {
            std::unique_lock<std::mutex> lk(mUpdateMutex);
            mUpdateCv.wait_for(lk, std::chrono::milliseconds(100),
                               [this]{ return mUpdatePending; });
            mUpdatePending = false;
        }

        // ── Snapshot + build (always: either forced or base-rate tick) ────────
        auto tb = clock::now();
        memcpy(shadow_buffer, fbp, screensize);
        buildFrameBuffer();
        sumBuildUs += std::chrono::duration_cast<us>(clock::now() - tb).count();
        framePending = true;

        // ── Sync to TE blanking edge, then send pre-built frame ──────────────
        bool gotTE = waitForTE();
        if (!gotTE) teTimeouts++;

        auto ts = clock::now();
        sendFrameToLcd();
        sumSendUs += std::chrono::duration_cast<us>(clock::now() - ts).count();
        framePending = false;
        frameCount++;

        // ── Stats: print once per second ─────────────────────────────────────
        auto elapsed = std::chrono::duration_cast<us>(clock::now() - periodStart).count();
        if (elapsed >= 1000000) {
            qDebug() << "TE sync:"
                     << (frameCount - teTimeouts) << "real /"
                     << teTimeouts << "timeouts  |"
                     << "send" << (frameCount ? sumSendUs / frameCount : 0) << "us  |"
                     << "build" << (frameCount ? sumBuildUs / frameCount : 0) << "us  |"
                     << frameCount << "fps";
            frameCount  = 0;
            teTimeouts  = 0;
            sumSendUs   = 0;
            sumBuildUs  = 0;
            periodStart = clock::now();
        }

#ifdef FB_TO_UDP
        sendFramebufferUdp();
#endif
    }

    // Cleanup
    if (close(fb_fd) < 0) {
        perror("close");
    }

    delete[] shadow_buffer;
    shadow_buffer = nullptr;

    mFbp = nullptr;  // Invalidate before unmap; setLandscapeMode() will noop if called now
    if (munmap(fbp, screensize) < 0) {
        perror("munmap");
    }

    qDebug() << "ST7306 SPI thread finished";
}

pixel_t Fb2SPIThread::getPixel(long x, long y, uint8_t *p)
{
    // Bounds checking
    if (x < 0 || y < 0 || x >= (long)vinfo.xres || y >= (long)vinfo.yres) {
        return 0;
    }

    long location = (x + vinfo.xoffset) * (vinfo.bits_per_pixel / 8) +
                    (y + vinfo.yoffset) * finfo.line_length;
    return *((pixel_t*)(p + location));
}

void Fb2SPIThread::forceUpdate()
{
    {
        std::lock_guard<std::mutex> lk(mUpdateMutex);
        mUpdatePending = true;
    }
    mUpdateCv.notify_one();
}

void Fb2SPIThread::setDarkTheme(bool dark)
{
    mDarkTheme = dark;
}

void Fb2SPIThread::setLandscapeMode(bool landscapeActive)
{
    if (mLandscapeMode == landscapeActive)
        return;

    mLandscapeMode = landscapeActive;
    mNeedLutRecompute = true;  // Picked up by run() between flushes
    forceUpdate();             // Wake the sleep loop immediately
}
