/* 
 * The MIT License (MIT)
 *
 * Copyright (c) 2019 Ha Thach (tinyusb.org)
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 *
 */

#ifndef _TUSB_CONFIG_H_
#define _TUSB_CONFIG_H_

#ifdef __cplusplus
 extern "C" {
#endif

//--------------------------------------------------------------------
// COMMON CONFIGURATION
//--------------------------------------------------------------------

// defined by compiler flags for flexibility
#ifndef CFG_TUSB_MCU
  #error CFG_TUSB_MCU must be defined
#endif

// Enable host stack. The USB transport follows the board's force-included
// cflags header: HAS_USBPIO selects Pico-PIO-USB (Fruit Jam, Feather RP2350),
// otherwise the RP2350's native USB controller is the host port
// (adafruitdvisd, murmulatorm2). This header reaches every TU — including
// tinyusb's — so hcd_rp2040.c / hcd_pio_usb.c select themselves off this.
#define CFG_TUH_ENABLED     1
#ifdef HAS_USBPIO
#define CFG_TUH_RPI_PIO_USB 1
#else
#define CFG_TUH_RPI_PIO_USB 0
#endif

#if DUKE_USB_CDC_STDIO
  // RHPort 0 is the console (device, see the end of this file); the host is on
  // PIO USB. Both are started with tusb_init(rhport, init), so no port mode here.
#elif CFG_TUSB_MCU == OPT_MCU_LPC43XX || CFG_TUSB_MCU == OPT_MCU_LPC18XX || CFG_TUSB_MCU == OPT_MCU_MIMXRT10XX
  #define CFG_TUSB_RHPORT0_MODE       (OPT_MODE_HOST | OPT_MODE_HIGH_SPEED)
#else
  #define CFG_TUSB_RHPORT0_MODE       OPT_MODE_HOST
#endif

#ifndef CFG_TUSB_OS
#define CFG_TUSB_OS                 OPT_OS_NONE
#endif

// CFG_TUSB_DEBUG is defined by compiler in DEBUG build
// #define CFG_TUSB_DEBUG           0

/* USB DMA on some MCUs can only access a specific SRAM region with restriction on alignment.
 * Tinyusb use follows macros to declare transferring memory so that they can be put
 * into those specific section.
 * e.g
 * - CFG_TUSB_MEM SECTION : __attribute__ (( section(".usb_ram") ))
 * - CFG_TUSB_MEM_ALIGN   : __attribute__ ((aligned(4)))
 */
#ifndef CFG_TUSB_MEM_SECTION
#define CFG_TUSB_MEM_SECTION
#endif

#ifndef CFG_TUSB_MEM_ALIGN
#define CFG_TUSB_MEM_ALIGN          __attribute__ ((aligned(4)))
#endif

// No USB_MAX_ENDPOINTS here (it used to be 4): newer TinyUSB sizes the native host
// driver's endpoint pool by it (hcd_rp2040.c ep_pool), whose first entry is kept for
// enumeration. With 4, a hub (EP0 and its interrupt endpoint) and the EP0 of one device
// behind it filled the pool, and that device's interrupt endpoint failed to open. The SDK
// default is 16.
//--------------------------------------------------------------------
// CONFIGURATION
//--------------------------------------------------------------------

// Size of buffer to hold descriptors and other data used for enumeration
// (gamepad report descriptors can exceed 128 bytes)
#define CFG_TUH_ENUMERATION_BUFSIZE 256

#define CFG_TUH_HUB                 1
#define CFG_TUH_CDC                 0
#define CFG_TUH_MSC                 0
#define CFG_TUH_VENDOR              0

// XInput host class driver (3rdparty/tusb_xinput) for Xbox-style controllers
#define CFG_TUH_XINPUT              1

// max device support (excluding hub device)
//#define CFG_TUH_DEVICE_MAX          (CFG_TUH_HUB ? 4 : 1) // hub typically has 4 ports
// note tinyusb is very wasteful on space
#define CFG_TUH_DEVICE_MAX          3
#define CFG_TUH_HID                 6 // keyboard + mouse + gamepad, some with several HID interfaces each
//------------- HID -------------//
#define CFG_TUH_HID_EPIN_BUFSIZE    64
//#define CFG_TUH_HID_EPOUT_BUFSIZE   64
// not sure we send much
#define CFG_TUH_HID_EPOUT_BUFSIZE   16

//--------------------------------------------------------------------
// DEVICE: the console over USB CDC (DUKE_USB_CDC_STDIO)
//--------------------------------------------------------------------
// The Fruit Jam Touch Deck has a button on GPIO 44, the UART's TX, so stdio runs
// over USB CDC on the RP2350's own USB port (RHPort 0) instead, through the Pico
// SDK's stdio_usb and its default descriptors (src/pico/CMakeLists.txt). The
// device is started before stdio (duke_boot.c) and pumped by stdio_usb in a
// low-priority interrupt; the USB host stays on PIO USB.
#if DUKE_USB_CDC_STDIO
#if !CFG_TUH_RPI_PIO_USB
#error "DUKE_USB_CDC_STDIO needs the USB host on PIO USB: the native port is the console"
#endif
#define CFG_TUD_ENABLED             1
#define CFG_TUD_ENDPOINT0_SIZE      64
#define CFG_TUD_CDC                 1
#define CFG_TUD_CDC_RX_BUFSIZE      256
#define CFG_TUD_CDC_TX_BUFSIZE      1024
#define CFG_TUD_CDC_EP_BUFSIZE      64
#define CFG_TUD_MSC                 0
#define CFG_TUD_HID                 0
#define CFG_TUD_MIDI                0
#define CFG_TUD_VENDOR              0
#endif

#ifdef __cplusplus
 }
#endif

#endif /* _TUSB_CONFIG_H_ */
