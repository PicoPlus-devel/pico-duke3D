// duke_lcd.h — the ILI9341 SPI LCD of the Adafruit Fruit Jam Touch Deck
// (DUKE_LCD), in place of HDMI. See duke_lcd.c.
#ifndef DUKE_LCD_H
#define DUKE_LCD_H 1

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Brings up the panel and launches core1 on the given stack. Core1 then runs
// the LCD's interrupts and a steady 60 Hz tick, which calls vsync_cb at every
// vertical blank as the HDMI driver does, and calls bg_task in its main loop.
void duke_lcd_init(void (*vsync_cb)(void), void (*bg_task)(void),
                   uint32_t *core1_stack, size_t core1_stack_bytes);

// The picture the whole screen shows from the next send on: w x h RGB555 pixels,
// scaled to 320x240.
void duke_lcd_show(const uint16_t *rgb555, uint16_t w, uint16_t h);

// A send still has to read the picture: it must not be changed yet.
bool duke_lcd_busy(void);

// The picture is complete: send it.
void duke_lcd_present(void);

#ifdef __cplusplus
}
#endif

#endif // DUKE_LCD_H
