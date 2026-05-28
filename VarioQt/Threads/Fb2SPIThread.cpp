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

#include "Utils/spidev.h"
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/mman.h>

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

    // Allocate shadow buffer for framebuffer snapshot
    shadow_buffer = new uint8_t[FB_WIDTH * FB_HEIGHT * 4];
    memset(shadow_buffer, 0xFF, FB_WIDTH * FB_HEIGHT * 4);

    // Open SPI device
    fd = open("/dev/spidev0.0", O_RDWR);
    if (fd < 0) {
        pabort("Failed to open SPI device");
    }

    initGpio();
    initSpi();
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

    // Request lines as outputs
    if (gpiod_line_request_output(line_dc, "fb2spi_dc", 0) < 0 ||
        gpiod_line_request_output(line_rst, "fb2spi_rst", 1) < 0) {
        qWarning() << "Failed to request GPIO lines as outputs";
        return;
    }

    qDebug() << "GPIO initialized: DC=PE0 (GPIO" << PIN_DC << "), RST=PE4 (GPIO" << PIN_RST << ")";
#endif
}

void Fb2SPIThread::deinitGpio()
{
#ifdef __ARMEL__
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

void Fb2SPIThread::computeLuTable(uint8_t *vmem16, bool rotate)
{
    luTablePos = 0;

    if (rotate)
    {
        // Landscape: Qt renders into a 400-wide × 300-tall framebuffer (axes swapped vs portrait).
        // The ST7306 hardware stays in its native portrait scan order (300 cols × 400 rows).
        // We perform a 90° CW rotation entirely in the LUT (no MADCTL change needed).
        //
        // Rotation formula (CW, no mirror):
        //   display (col=c, row=r) → FB (fb_x = r,  fb_y = (DISPLAY_WIDTH-1) - c)
        //
        // Corner check (display is 300 cols × 400 rows, landscape FB is 400×300):
        //   top-left  (c=0,   r=0)   → FB (0,   299) = bottom-left  ✓
        //   top-right (c=299, r=0)   → FB (0,   0)   = top-left     ✓
        //   bot-right (c=299, r=399) → FB (399, 0)   = top-right    ✓
        //   bot-left  (c=0,   r=399) → FB (399, 299) = bottom-right ✓
        for (int display_row = 0; display_row < DISPLAY_HEIGHT; display_row += 2) {
            for (int display_col = 0; display_col < DISPLAY_WIDTH; display_col++) {
                // Row display_row
                luTable[luTablePos++] = (unsigned int)getPixelLocation(
                    display_row, (DISPLAY_WIDTH - 1) - display_col, vmem16);
                // Row display_row+1
                if ((display_row + 1) < DISPLAY_HEIGHT) {
                    luTable[luTablePos++] = (unsigned int)getPixelLocation(
                        display_row + 1, (DISPLAY_WIDTH - 1) - display_col, vmem16);
                } else {
                    luTable[luTablePos++] = (unsigned int)getPixelLocation(
                        display_row, (DISPLAY_WIDTH - 1) - display_col, vmem16);
                }
            }
        }
    }
    else
    {
        // Portrait: Qt renders into a 300-wide × 400-tall framebuffer.
        // Direct mapping: display (col, row) → FB (col + x_offset, row).
        const int x_offset = (FB_WIDTH - DISPLAY_WIDTH) / 2;  // centres FB if wider than display
        for (int display_row = 0; display_row < DISPLAY_HEIGHT; display_row += 2) {
            for (int display_col = 0; display_col < DISPLAY_WIDTH; display_col++) {
                // Row display_row
                luTable[luTablePos++] = (unsigned int)getPixelLocation(display_col + x_offset, display_row, vmem16);
                // Row display_row+1
                if ((display_row + 1) < DISPLAY_HEIGHT) {
                    luTable[luTablePos++] = (unsigned int)getPixelLocation(display_col + x_offset, display_row + 1, vmem16);
                } else {
                    luTable[luTablePos++] = (unsigned int)getPixelLocation(display_col + x_offset, display_row, vmem16);
                }
            }
        }
    }

    qDebug() << "Lookup table computed:" << luTablePos << "entries, landscape=" << rotate;
}

void Fb2SPIThread::st7306_flush()
{
    // Start timing
    auto start_time = std::chrono::high_resolution_clock::now();

    const uint8_t X_MEM_WIDTH = 25;
    const uint8_t X_MEM_Start = 18;
    const uint8_t Y_MEM_WIDTH = 200;
    const uint8_t Y_MEM_Start = 0;

    // Set column address
    const uint8_t caset_data[] = {X_MEM_Start, (uint8_t)(X_MEM_Start + X_MEM_WIDTH - 1)};
    st7306_write_cmd_with_data(ST7306_CASET, caset_data, 2);

    // Set row address
    const uint8_t raset_data[] = {Y_MEM_Start, (uint8_t)(Y_MEM_Start + Y_MEM_WIDTH - 1)};
    st7306_write_cmd_with_data(ST7306_RASET, raset_data, 2);

    // Start RAM write
    st7306_write_cmd(ST7306_RAMWR);

    // Constants
    const int BLOCK_W = 12;
    const int chunk_size = 3750;
    const int row_pairs_per_chunk = 50;

    // Static buffer to avoid repeated allocations
    static uint8_t frame_buffer[chunk_size];

    // Reset lookup table pointer
    luptr = luTable;

    setGpio(PIN_DC, 1);

    // Split into 4 transactions
    for (int chunk = 0; chunk < 4; chunk++) {
        int buffer_idx = 0;
        int start_y = chunk * row_pairs_per_chunk * 2;
        int end_y = start_y + (row_pairs_per_chunk * 2);

        // Fill buffer for this chunk
        for (int y = start_y; y < end_y; y += 2) {
            for (int x = 0; x < DISPLAY_WIDTH; x += BLOCK_W) {
                uint32_t word24 = 0;

                // Interleave pixels from two rows (12 pixels per block)
                for (int i = 0; i < BLOCK_W; ++i) {
                    // P1: row y, col x+i
                    bool pixel1_on = false;
                    if ((x + i) < DISPLAY_WIDTH && y < DISPLAY_HEIGHT) {
                        pixel_t pixel = *((pixel_t*) *luptr);

                        bool match;
                        if (mDarkTheme) {
                            // Dark theme: bright pixels = black on display (inverted)
                            if((pixel & 0xFF) >= 0x80 && (pixel & 0xFF00) >= 0x8000 && (pixel & 0xFF0000) >= 0x800000) {
                                match = false;
                            } else {
                                match = true;
                            }
                        } else {
                            // Light theme: dark pixels = black on display
                            if((pixel & 0xFF) >= 0x80 && (pixel & 0xFF00) >= 0x8000 && (pixel & 0xFF0000) >= 0x800000) {
                                match = false;
                            } else {
                                match = true;
                            }
                        }

                        pixel1_on = match;
                    }
                    luptr++;

                    // P2: row y+1, col x+i
                    bool pixel2_on = false;
                    if ((x + i) < DISPLAY_WIDTH && (y + 1) < DISPLAY_HEIGHT) {
                        pixel_t pixel = *((pixel_t*) *luptr);

                        bool match;
                        if (mDarkTheme) {
                            // Dark theme: bright pixels = black on display (inverted)
                            if((pixel & 0xFF) >= 0x80 && (pixel & 0xFF00) >= 0x8000 && (pixel & 0xFF0000) >= 0x800000) {
                                match = false;
                            } else {
                                match = true;
                            }
                        } else {
                            // Light theme: dark pixels = black on display
                            if((pixel & 0xFF) >= 0x80 && (pixel & 0xFF00) >= 0x8000 && (pixel & 0xFF0000) >= 0x800000) {
                                match = false;
                            } else {
                                match = true;
                            }
                        }

                        pixel2_on = match;
                    }
                    luptr++;

                    // Pack into 24-bit word (ST7306 format)
                    // Bit layout: P1[11] P2[11] P1[10] P2[10] ... P1[0] P2[0]
                    if (pixel1_on) {
                        word24 |= (1u << (23 - (2 * i + 1)));
                    }
                    if (pixel2_on) {
                        word24 |= (1u << (23 - 2 * i));
                    }
                }

                // Split into 3 bytes and store in buffer
                frame_buffer[buffer_idx++] = (word24 >> 16) & 0xFF;
                frame_buffer[buffer_idx++] = (word24 >> 8) & 0xFF;
                frame_buffer[buffer_idx++] = word24 & 0xFF;
            }
        }

        // Send this chunk via SPI
        writeSpi(frame_buffer, chunk_size);
    }

    // End timing and print duration
    auto end_time = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time);
    qDebug() << "st7306_flush() took:" << duration.count() << "us ("
             << (duration.count() / 1000.0) << "ms)";
}

void Fb2SPIThread::run()
{
    int fb_fd = -1;

    qDebug() << "ST7306 SPI thread started";

    // Framebuffer setup
    if ((fb_fd = open("/dev/fb0", O_RDWR)) < 0) {
        perror("open /dev/fb0");
        return;
    }

    // Get variable screen information
    ioctl(fb_fd, FBIOGET_VSCREENINFO, &vinfo);
    vinfo.grayscale = 0;
    vinfo.bits_per_pixel = BITS_PER_PIXEL;
    ioctl(fb_fd, FBIOPUT_VSCREENINFO, &vinfo);
    ioctl(fb_fd, FBIOGET_VSCREENINFO, &vinfo);

    // Get fixed screen information
    ioctl(fb_fd, FBIOGET_FSCREENINFO, &finfo);

    long screensize = vinfo.yres_virtual * finfo.line_length;

    uint8_t *fbp = (uint8_t *)mmap(0, screensize, PROT_READ, MAP_SHARED, fb_fd, (off_t)0);
    if (fbp == MAP_FAILED) {
        perror("mmap");
        close(fb_fd);
        return;
    }

    // Store for access by setLandscapeMode() (called from another thread)
    mFbp = fbp;

    qDebug() << "Framebuffer:" << vinfo.xres << "x" << vinfo.yres
             << "at" << vinfo.bits_per_pixel << "bpp";
    qDebug() << "Display: 300x400";

    // Compute lookup table once (respects current landscape mode)
    computeLuTable(fbp, mLandscapeMode);

    while (!done) {
        // Recompute LUT if landscape mode changed since last flush
        if (mNeedLutRecompute.exchange(false)) {
            qDebug() << "LUT recompute triggered, landscape=" << mLandscapeMode;
            computeLuTable(fbp, mLandscapeMode);
        }

        // Flush to display (reads directly from framebuffer via lookup table)
        st7306_flush();

#ifdef FB_TO_UDP
        sendFramebufferUdp();
#endif

        // Refresh rate control
        for (int i = 0; i < 10; i++) {
            QThread::msleep(10);
            if (mPerformForcedUpdate) {
                mPerformForcedUpdate = false;
                break;
            }
        }
    }

    // Cleanup
    if (close(fb_fd) < 0) {
        perror("close");
    }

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

long Fb2SPIThread::getPixelLocation(long x, long y, uint8_t *p)
{
    long location = (x + vinfo.xoffset) * (vinfo.bits_per_pixel / 8) +
                    (y + vinfo.yoffset) * finfo.line_length;
    return (long)p + location;
}

void Fb2SPIThread::forceUpdate()
{
    mPerformForcedUpdate = true;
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
