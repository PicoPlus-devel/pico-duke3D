#ifndef DUKE3D_FRUITJAMTD_CFLAGS_H
#define DUKE3D_FRUITJAMTD_CFLAGS_H 1
//
// Board configuration for pico-duke3D on the Adafruit Fruit Jam with the Fruit
// Jam Touch Deck 2.8" (Rev B) (HW_CONFIG 19): the Fruit Jam (fruitjam_cflags.h)
// with the picture on the Deck's ILI9341 320x240 SPI LCD instead of HDMI
// (src/pico/duke_lcd.c), the sound on the Fruit Jam's own audio output, and the
// console over USB CDC on the USB-C port: the Deck wires a button to GPIO 44,
// the Fruit Jam's UART TX. The two USB-A ports stay USB hosts on PIO USB.
// Touch and the Deck buttons are not used.
//
// Force-included into every translation unit (see the build script's
// -include). The vendored pico_shared drivers read these macros at compile
// time (HSTX lane pins, I2S/TLV320 pins, I2C bus, SD pins, PSRAM CS). Because
// the pico-sdk board header (adafruit_fruit_jam.h) guards its own defaults
// with #ifndef, anything defined here wins.
//
// Pin values mirror pico-infonesPlus/pico_shared BoardConfigs.cmake HW_CONFIG 8
// and fruitjam-doom's fruitjam_cflags.h. Doom-specific bits (TINY_WAD_ADDR,
// SAVE_FLASH_BASE, HSTX_DI_RING_ADDRESS, scanvideo pins) are intentionally
// omitted for the M0 bring-up; add them when the SRAM map gets tight.
//

// The cheap AliExpress MantaPad (VID 081f) can act as a NES or a SNES pad, and
// pico_shared defaults it to NES mode until the player presses Y. NES mode
// reports only two face buttons, and since its "NES B" IS the physical SNES X,
// the pad's X arrives as logical A and its A arrives as logical B -- which is
// bound to Escape, so pressing what looks like fire opened the menu. Duke needs
// all four face buttons regardless, so default to SNES mode. See
// 3rdparty/pico_shared_drivers/usb_hid/hid_app.cpp and README.md.
#define MANTAPAD_DEFAULT_SNES_MODE 1

// pico_shared BoardConfigs identity of this board (consumed by nespad.cpp in
// later milestones to pick its PIO program variant).
#define HW_CONFIG 19

// --- Console: USB CDC, no UART ---------------------------------------------
// GPIO 44 is a Deck button. stdio runs over USB CDC on the native USB port
// (-DDUKE_USB_CDC_STDIO=ON in the build scripts, which this repeats for the C
// code); NO_USE_UART keeps the hard-fault report off the UART (duke_boot.c).
#define DUKE_USB_CDC_STDIO 1
#define NO_USE_UART 1

// --- LCD (3rdparty/pico_shared_drivers/drivers/ili9341) ----------------------
// In place of HDMI (-DDUKE_LCD=ON in the build scripts, which this repeats for
// the C code, the engine included). Values as pico_shared BoardConfigs.cmake
// HW_CONFIG 19.
#define DUKE_LCD 1
#define LCD_SPI spi1
#define LCD_PIN_SCK 30
#define LCD_PIN_MOSI 31
#define LCD_PIN_MISO 28          // scan line read-back
#define LCD_PIN_CS 6
#define LCD_PIN_DC 7
#define LCD_PIN_RST 41
#define LCD_PIN_BL 10
#define LCD_PIN_HOLD_HIGH 46     // the ESP32-C6's chip select on the same bus
// clk_peri is 384 MHz (duke_boot.c), so 64 MHz is the divisor 6.
#define LCD_SPI_MAX_HZ 64000000

// RGB555 packing (R in bits 14-10, G 9-5, B 4-0), the format of the surface
// the LCD driver sends (as on HDMI).
#define PICO_SCANVIDEO_PIXEL_RCOUNT 5
#define PICO_SCANVIDEO_PIXEL_GCOUNT 5
#define PICO_SCANVIDEO_PIXEL_BCOUNT 5
#define PICO_SCANVIDEO_PIXEL_RSHIFT 10
#define PICO_SCANVIDEO_PIXEL_GSHIFT 5
#define PICO_SCANVIDEO_PIXEL_BSHIFT 0

// --- I2S audio + TLV320DAC3100 codec ----------------------------------------
#define PICO_AUDIO_I2S_DATA_PIN 24
#define PICO_AUDIO_I2S_CLOCK_PIN_BASE 26
#define PICO_AUDIO_I2S_CLOCK_PINS_SWAPPED 0
#define PICO_AUDIO_I2S_PIO 1
#define PICO_AUDIO_I2S_RESET_PIN 22
#define PICO_AUDIO_I2S_INTERRUPT_PIN 23
#define PICO_AUDIO_I2S_INTERRUPT_IS_BUTTON 0
// I2C bus for the TLV320DAC3100 codec (macros consumed by tlv320dac3100.c).
// The very same bus and pins are the Wii extension port on the STEMMA QT
// connector, read by src/pico/duke_wiipad.cpp — which is why the pad has to be
// brought up before the codec, see duke_wiipad_init(). -1 would disable it.
#define WIIPAD_I2C i2c0
#define WII_PIN_SDA 20
#define WII_PIN_SCL 21
// 48 kHz as on the Fruit Jam (no HDMI here, but the same I2S set-up).
#define PICO_SOUND_SAMPLE_FREQ 48000

// Audio buffering for the FRAME-CONTEXT pump: the mixer only advances when
// the game pumps it (per frame / faketimerhandler / sampletimer), so the sink
// rings must bridge the longest gap between pumps (heavy scenes can exceed
// 30 ms). I2S ring: 4096 samples = 85 ms (must be a power of two).
#define I2S_AUDIO_RING_SIZE 4096

// --- SD card (hardware SPI0; PIO-SPI fallback available) --------------------
#define SD_TX 35   // MOSI
#define SD_RX 36   // MISO
#define SD_SCK 34
#define SD_CS 39
#define USE_SD 1
#define SDCARD_SPI spi0
#define SDCARD_PIO pio1

// --- PSRAM (8 MB APS6404 on QMI CS1 = GPIO 47) ------------------------------
#define PSRAM_CS_PIN 47

// --- Status LEDs (src/pico/duke_leds.c) -------------------------------------
// -1 means the board does not have it, the same convention as the Wii pins
// above. Plain onboard LED, blinked every 60 game frames. = PICO_DEFAULT_LED_PIN.
#define DUKE_LED_PIN 29
// The 5 onboard NeoPixels, driven as an audio VU meter (ported from
// pico-infonesPlus' vumeter.cpp, which this board also runs).
// = PICO_DEFAULT_WS2812_PIN. Being above GPIO 31 this needs a PIO whose GPIO
// base can be moved to 16, which only the otherwise-unused pio2 can offer.
#define DUKE_VU_WS2812_PIN 32

// --- USB host on Pico-PIO-USB -----------------------------------------------
// Selects the Pico-PIO-USB host stack (duke_usb_input.cpp). The clock path no
// longer depends on it: duke_boot.c picks it from the CPU clock.
#define HAS_USBPIO
#define PIN_USB_HOST_DP (1u)
#define PIN_USB_HOST_DM (2u)
#define PIN_USB_HOST_VBUS (11u)

#endif // DUKE3D_FRUITJAMTD_CFLAGS_H
