//
//  duke_lcd.c — Duke on the ILI9341 SPI LCD of the Adafruit Fruit Jam Touch
//  Deck (DUKE_LCD), in place of the HSTX HDMI output.
//
//  The display is driven by the scan-out engine of pico_shared's standalone
//  ili9341 driver (3rdparty/pico_shared_drivers/drivers/ili9341): core1 runs
//  its interrupts and a steady 60 Hz tick that stands in for the HDMI vertical
//  sync, and core1's main loop runs the audio pump as on HDMI. pico_display.c
//  keeps its structure: the game frame is converted into the RGB555 surface
//  s_rgb, which the panel shows. The panel is written in ON_DEMAND mode: a send
//  starts only after a frame is complete, and the next conversion waits until
//  the send has read it (duke_lcd_busy), so the picture never tears. Between
//  frames, such as during the DOS start-up text, the engine sends the surface
//  again by itself every 100 ms.
//

#include "duke_lcd.h"

#include <stdio.h>

#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "hardware/dma.h"

#include "ili9341.h"
#include "ili9341_scan.h"
#include "ili9341_tick.h"

#ifndef LCD_SPI_MAX_HZ
#define LCD_SPI_MAX_HZ 62500000
#endif
#ifndef LCD_SPI_READ_HZ
#define LCD_SPI_READ_HZ 6000000
#endif
#ifndef LCD_SPI_MODE
// Mode 3: the PL022 sends 16-bit words back to back only with SPH=1.
#define LCD_SPI_MODE 3
#endif
#ifndef LCD_FLIP_X
#define LCD_FLIP_X 0
#endif
#ifndef LCD_FLIP_Y
#define LCD_FLIP_Y 0
#endif
#ifndef LCD_PIN_HOLD_HIGH
#define LCD_PIN_HOLD_HIGH -1
#endif
// Panel refresh calibrated to 60.000 Hz, and a "vertical blank" as long as the
// one of 640x480 HDMI (45 of 525 lines).
#define LCD_FRAME_MHZ 60000
#define LCD_VBLANK_US 1430

static void (*s_vsync_cb)(void);
static void (*s_bg_task)(void);
static uint s_dma_ch;

// The tick, in an interrupt on core1.
static void __not_in_flash_func(on_tick)(bool vblank_start)
{
    if (vblank_start && s_vsync_cb) {
        s_vsync_cb();
    }
}

static void __not_in_flash_func(duke_lcd_core1_run)(void)
{
    lcd_tick_start(on_tick, LCD_VBLANK_US);
    lcd_scan_core_start(s_dma_ch);
    while (true) {
        void (*const task)(void) = s_bg_task;
        if (task) {
            task();
        }
    }
}

void duke_lcd_init(void (*vsync_cb)(void), void (*bg_task)(void),
                   uint32_t *core1_stack, size_t core1_stack_bytes)
{
    const ili9341_config_t c = {
        .spi = LCD_SPI,
        .pin_sck = LCD_PIN_SCK,
        .pin_mosi = LCD_PIN_MOSI,
        .pin_miso = LCD_PIN_MISO,
        .pin_cs = LCD_PIN_CS,
        .pin_dc = LCD_PIN_DC,
        .pin_rst = LCD_PIN_RST,
        .pin_bl = LCD_PIN_BL,
        .pin_hold_high = LCD_PIN_HOLD_HIGH,
        .write_hz = LCD_SPI_MAX_HZ,
        .read_hz = LCD_SPI_READ_HZ,
        .spi_mode = LCD_SPI_MODE,
        .flip_x = LCD_FLIP_X,
        .flip_y = LCD_FLIP_Y,
    };
    ili9341_init(&c, LCD_FRAME_MHZ);
    lcd_scan_init();
    lcd_scan_set_mode(LCD_SCAN_ON_DEMAND);
    // Claimed here, on core0; lcd_scan_core_start() takes a claimed channel as it is.
    s_dma_ch = (uint)dma_claim_unused_channel(true);
    s_vsync_cb = vsync_cb;
    s_bg_task = bg_task;
    multicore_launch_core1_with_stack(duke_lcd_core1_run, core1_stack, core1_stack_bytes);
    const ili9341_info_t *info = ili9341_get_info();
    printf("pico_display: LCD 320x240 up (ILI9341, %lu Hz SPI, %lu.%03lu Hz refresh)\n",
           (unsigned long)info->write_hz,
           (unsigned long)(info->frame_mhz / 1000),
           (unsigned long)(info->frame_mhz % 1000));
}

void duke_lcd_show(const uint16_t *rgb555, uint16_t w, uint16_t h)
{
    const lcd_source_t src = {
        .base = rgb555,
        .stride = w,
        .w = w,
        .h = h,
        .fmt = LCD_FMT_RGB555,
        .lut = NULL,
        .rowmap = NULL,
    };
    const lcd_rect_t dst = {0, 0, ILI9341_WIDTH, ILI9341_HEIGHT};
    lcd_scan_set_view(&src, &dst);
}

bool duke_lcd_busy(void)
{
    return lcd_scan_fb_busy();
}

void duke_lcd_present(void)
{
    lcd_scan_present(NULL);
}
