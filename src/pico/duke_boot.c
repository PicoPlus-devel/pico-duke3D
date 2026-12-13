//
//  duke_boot.c — RP2350 entry point for the Duke3D game image.
//
//  Brings up the hardware (clocks 384 MHz + 126 MHz clk_hstx, PSRAM, SD) then
//  calls the renamed Duke entry Duke3D_main(). Video/audio come up inside
//  Duke's own init (_platform_init -> pico_display). Clock sequence is the
//  proven Fruit Jam path shared with the M0 bring-up (pico_main.c), with the
//  clk_hstx source branching on the board's USB transport — see setup_clocks.
//
#include <stdio.h>

#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "hardware/clocks.h"
#include "hardware/pll.h"
#include "hardware/vreg.h"
#include "hardware/uart.h"
#include "hardware/watchdog.h"
#include "hardware/structs/qmi.h"
#if DUKE_USB_CDC_STDIO
#include "tusb.h"
#endif

#include "duke_boot.h"
#include "duke_dostext.h"
#include "duke_fatal.h"
#include "duke_leds.h"
#include "duke_wiipad.h"

// ---------------------------------------------------------------------------
// Hardfault breadcrumb (system-freeze diagnosis). Raw UART register writes —
// no stdio, no locks — so it works from any context on either core. If the
// freeze is a crash, this prints "!HF sp=... pc=... lr=..."; if NOTHING
// appears and the system is frozen, it's a bus-level wedge (nothing executes,
// not even the fault handler) — a decisive distinction.
//
// NO_USE_UART boards (Murmulator M2, whose GPIO 0/1 carry the Wii connector)
// have no console at all, and uart0 is never taken out of reset there — poking
// its registers would fault inside the fault handler. The handler stays
// installed so a debugger still lands on a known symbol, it just has nothing
// to print to. The other boards print to uart_default, the console's UART
// (UART1 on the Pico Computer 3, UART0 elsewhere).
// ---------------------------------------------------------------------------
#if NO_USE_UART
#define hf_putc(c)  ((void)(c))
#else
#define hf_putc(c)  uart_putc_raw(uart_default, (c))
#endif

static void hf_puthex(uint32_t v)
{
    for (int i = 28; i >= 0; i -= 4) {
        int d = (v >> i) & 0xf;
        hf_putc(d < 10 ? ('0' + d) : ('a' + d - 10));
    }
}

static void hf_puts(const char *p) { for (; *p; p++) hf_putc(*p); }
static void hf_field(const char *name, uint32_t v) { hf_puts(name); hf_puthex(v); }

// The exception frame is [r0 r1 r2 r3 r12 lr pc xpsr] at the SP in use when the
// fault was taken. Reading MSP from inside a normal C function gets this WRONG:
// the compiler's prologue has already pushed registers, so the frame is not at
// MSP and lr/pc come out as neighbouring garbage. That is not hypothetical -- it
// had this handler reporting pc=0x00000040 for a fault whose real PC was
// 0x1002d3c2, which sent a debugging session chasing a wild branch that never
// happened. Hence the naked trampoline: nothing is pushed, so r0 is the frame.
//
// Also dump the fault status registers. CFSR/HFSR say WHAT went wrong in one
// read (0x01000000 = UFSR UNALIGNED, 0x00000100 = BFSR IBUSERR, 0x00000082 =
// MMFSR DACCVIOL+MMARVALID, ...), which beats inferring it from an address.
void hf_report(uint32_t *sp)
{
    hf_field("\n!HF pc=", sp[6]);
    hf_field(" lr=",  sp[5]);
    hf_field(" psr=", sp[7]);
    hf_field(" sp=",  (uint32_t)sp);
    hf_field("\n!HF cfsr=", *(volatile uint32_t *)0xE000ED28u);
    hf_field(" hfsr=",       *(volatile uint32_t *)0xE000ED2Cu);
    hf_field(" mmfar=",      *(volatile uint32_t *)0xE000ED34u);
    hf_field(" bfar=",       *(volatile uint32_t *)0xE000ED38u);
    hf_puts("\n");
    while (1) { __asm volatile("nop"); }
}

__attribute__((naked)) void isr_hardfault(void)
{
    __asm volatile(
        "tst lr, #4\n"          // which stack was in use?
        "ite eq\n"
        "mrseq r0, msp\n"
        "mrsne r0, psp\n"
        "b hf_report\n"
    );
}

extern int  Duke3D_main(int argc, char **argv);
extern void duke_psram_init(void);          // SetupPsram + zero .psram_bss + heap
extern const char *duke_psram_error(void);  // NULL when the PSRAM is usable
extern void duke_fatfs_init(void);          // SD mount + chdir /roms/duke3d
extern void duke_video_ensure_up(void);     // HSTX + DOS console (pico_display.c)

// DUKE_CPU_KHZ picks the source of clk_hstx (126 MHz: the 25.2 MHz pixel
// clock), by the same rule as pico_shared's setClocksAndStartStdio():
// - a multiple of 48 MHz, such as 384000 (the default): USB and ADC are
//   divided from PLL_SYS, which leaves PLL_USB free to be a dedicated
//   126 MHz clk_hstx source;
// - 126000, 252000 or 504000: clk_hstx is clk_sys / 1, 2 or 4, and PLL_USB
//   keeps its 48 MHz for USB.
// Any other clock is refused. 378 MHz (clk_sys / 3) gives the TMDS bits an
// uneven duty cycle, because clk_hstx has no duty-cycle correction for odd
// divisors: some displays show that as dots.
#ifndef DUKE_CPU_KHZ
#define DUKE_CPU_KHZ 384000
#endif
#define DUKE_USB_ON_PLL_SYS (DUKE_CPU_KHZ % 48000 == 0 && DUKE_CPU_KHZ / 48000 <= 16)
#if !DUKE_USB_ON_PLL_SYS && DUKE_CPU_KHZ != 126000 && DUKE_CPU_KHZ != 252000 && DUKE_CPU_KHZ != 504000
#error DUKE_CPU_KHZ must be a multiple of 48000 (at most 768000), or 126000, 252000 or 504000
#endif

static void setup_clocks(void)
{
    // 1.35 V, as pico-quake2: the lowest usable setting (1.30 V has proven
    // unreliable at 378 MHz), and cooler than the 1.50 V the pico_shared
    // emulators use. Anything above VREG_VOLTAGE_MAX (1.30 V) needs the limit
    // lifted first.
    vreg_disable_voltage_limit();
    vreg_set_voltage(VREG_VOLTAGE_1_35);
    // Relax XIP timing before raising clk_sys: flash at most 96 MHz (384 / 4),
    // with the read sample delay scaled to stay at about the same time in ns.
    // Same formula as pico_shared: 0x60007304 at 384 MHz.
    {
        const uint32_t flash_div = (DUKE_CPU_KHZ + 95999) / 96000 < 4 ? 4 : (DUKE_CPU_KHZ + 95999) / 96000;
        const uint32_t rxdelay = (3 * DUKE_CPU_KHZ + 189000) / 378000;
        qmi_hw->m[0].timing = 0x60000000u | (14u << 11) | ((rxdelay > 7 ? 7 : rxdelay) << 8) | flash_div;
    }
    sleep_ms(100);
    set_sys_clock_khz(DUKE_CPU_KHZ, true);
    sleep_ms(100);

#if DUKE_USB_ON_PLL_SYS
    // Move USB and ADC to PLL_SYS (an exact integer divider) before PLL_USB is
    // retuned, so neither ever sees it change: the native USB host (Murmulator
    // M2, Pico 2 with the Adafruit DVI breakout, Olimex RP2040-PICO-PC) keeps
    // its 48 MHz. PLL_USB then becomes a dedicated 126 MHz clk_hstx source with
    // no divider at all, which keeps the TMDS bits clean on strict HDMI sinks.
    clock_configure(clk_usb, 0,
                    CLOCKS_CLK_USB_CTRL_AUXSRC_VALUE_CLKSRC_PLL_SYS,
                    DUKE_CPU_KHZ * 1000u, USB_CLK_HZ);
    clock_configure(clk_adc, 0,
                    CLOCKS_CLK_ADC_CTRL_AUXSRC_VALUE_CLKSRC_PLL_SYS,
                    DUKE_CPU_KHZ * 1000u, USB_CLK_HZ);
    pll_deinit(pll_usb);
    pll_init(pll_usb, 1, 756000000, 6, 1);   // 756 / 6 = 126 MHz
    clock_configure(clk_hstx, 0,
                    CLOCKS_CLK_HSTX_CTRL_AUXSRC_VALUE_CLKSRC_PLL_USB,
                    126000000u, 126000000u);
#else
    // clk_sys / 1, 2 or 4 (126, 252 or 504 MHz): no divider or an even one,
    // so the TMDS bits keep an even duty cycle. PLL_USB keeps its 48 MHz.
    clock_configure(clk_hstx, 0,
                    CLOCKS_CLK_HSTX_CTRL_AUXSRC_VALUE_CLK_SYS,
                    DUKE_CPU_KHZ * 1000u, 126000000u);
#endif
    // set_sys_clock_khz parked clk_peri on PLL_USB@48 MHz (which the path
    // above may just have retuned to 126) — put it on PLL_SYS at full speed,
    // before stdio_init_all derives its UART divisors from it.
    clock_configure(clk_peri, 0,
                    CLOCKS_CLK_PERI_CTRL_AUXSRC_VALUE_CLKSRC_PLL_SYS,
                    DUKE_CPU_KHZ * 1000u, DUKE_CPU_KHZ * 1000u);
}

// ---------------------------------------------------------------------------
// Exit path. Duke never returns from Duke3D_main(): quitting runs
// gameexit() -> Shutdown() -> ShutDown() (which writes the config) ->
// Error(EXIT_SUCCESS) -> exit(), and the engine's fatal paths (filesystem.c,
// tiles.c) call exit(0) directly. The SDK's exit() jumps straight to _exit()
// and deliberately does NOT run atexit handlers ("no desire to pull in
// __call_exitprocs"), so overriding the SDK's __weak _exit is the only hook
// that catches every way out.
//
// The stock _exit spins on __breakpoint(), i.e. quitting Duke currently wedges
// the board until a power cycle. Reset instead: the bootrom always runs
// whatever sits at the start of flash, so a BUILD_FOR_BOOTLOADER image lands
// back in the pico-bootLoader picker and a standalone image simply restarts
// Duke. No watchdog scratch handshake is needed for that — the picker is first
// in flash, so every reset reaches it.
//
// Non-zero status (a failed assert or abort()) does NOT reboot — that would
// throw the state away right when a debugger wants to inspect it. It hands over
// to duke_fatal(), which paints the reason on the HDMI console and then spins,
// so the state survives for a debugger AND a user with no serial cable finds out
// something died. (The stock __breakpoint() loop is gone: with no debugger
// attached BKPT escalates to a HardFault, and isr_hardfault's breadcrumb would
// then be the last thing on the UART instead of the reason.)
// ---------------------------------------------------------------------------
#if BUILD_FOR_BOOTLOADER
// ---------------------------------------------------------------------------
// pico-bootLoader attract mode. Local copy of the contract in
// pico_shared/attract.h (pico-bootLoader): the loader sets scratch[6] to
// 0xB007ED01 for every start, and for an attract-mode start scratch[7] to
// LOADER_ATTRACT_MAGIC with the game time in minutes in the low byte. The first
// input clears scratch[7] and Duke is the player's; otherwise, once the time is
// up, Duke resets with scratch[7] left as it is and the loader goes on to its
// next application.
// ---------------------------------------------------------------------------
#include "pico/binary_info.h"
// The loader picks Duke for attract mode only with this in the image, the game
// data on the card and PSRAM on the board ("@psram").
bi_decl(bi_program_feature("attract:@psram|/roms/duke3d/DUKE3D.GRP"));

#define LOADER_LAUNCH_MAGIC       0xB007ED01u
#define LOADER_ATTRACT_MAGIC      0xB007A000u
#define LOADER_ATTRACT_MAGIC_MASK 0xFFFFF000u
#define LOADER_ATTRACT_MINUTES    0x000000FFu

static bool duke_attract_active(void)
{
    const uint32_t w = watchdog_hw->scratch[7];
    return watchdog_hw->scratch[6] == LOADER_LAUNCH_MAGIC &&
           (w & LOADER_ATTRACT_MAGIC_MASK) == LOADER_ATTRACT_MAGIC &&
           (w & LOADER_ATTRACT_MINUTES) != 0;
}

void duke_attract_input(void)
{
    if (!duke_attract_active())
        return;
    watchdog_hw->scratch[7] = 0;
    printf("duke3d: attract mode: a player took over\n");
}

// Back to the loader with scratch[7] kept, so it goes on to its next
// application. As _exit(0) below, without the config write a quit makes:
// nobody played.
static void __attribute__((noreturn)) duke_attract_hand_back(void)
{
    stdio_flush();
    duke_leds_off();
    duke_wiipad_shutdown();
    watchdog_reboot(0, 0, 1);
    for (;;)
        tight_loop_contents();
}

// From the 2 ms I/O slot of duke_pico_idle(), so it costs nothing on the hot path.
void duke_attract_tick(void)
{
    if (!duke_attract_active())
        return;
    const uint32_t minutes = watchdog_hw->scratch[7] & LOADER_ATTRACT_MINUTES;
    if (time_us_64() < (uint64_t)minutes * 60u * 1000000u)
        return;
    printf("\nduke3d: attract mode: time is up, back to the bootloader\n");
    duke_attract_hand_back();
}

// From duke_fatal.c, once the error is on screen: in attract mode nobody is
// there to press RESET, so after a few seconds the loader goes on.
void duke_attract_after_fatal(void)
{
    if (!duke_attract_active())
        return;
    busy_wait_ms(5000);
    printf("duke3d: attract mode: error, back to the bootloader\n");
    duke_attract_hand_back();
}
#endif

void __attribute__((noreturn)) _exit(int status)
{
    // _nextpage() stops running from here on, so without this the heartbeat
    // freezes mid-blink and the VU meter holds its last pattern — through the
    // reset on the way out, and forever on the fatal branch. watchdog_reboot()
    // clears the PIO but not the pixels' latched colours.
    duke_leds_off();

    if (status == 0) {
        printf("\nduke3d: exit -> reset%s\n",
#if BUILD_FOR_BOOTLOADER
               " (returning to bootloader)"
#else
               ""
#endif
               );
        stdio_flush();
        // Hand the I2C bus back before the reset. pico-infonesPlus does the same
        // before its own reboot: a Wii pad left initialised across the reset has
        // been seen to hang the next boot. No-op unless a pad actually answered.
        duke_wiipad_shutdown();
        watchdog_reboot(0, 0, 1);
    } else {
        // Failed assert, abort(), or an Error() path that did not go through
        // duke_fatal itself. Say so on the HDMI output too — this is the last
        // chance to tell a user with no serial cable that something died, and
        // duke_fatal never returns, so the breakpoint loop below is unreachable
        // for this branch. (duke_fatal is re-entrancy guarded, so arriving here
        // from inside a fatal just parks.)
        printf("\nduke3d: exit(%d)\n", status);
        duke_fatal("Unexpected exit (status %d).", status);
    }
    while (1) {
        tight_loop_contents();
    }
}

// ---------------------------------------------------------------------------
// The OPTIONS menu's "BOOTSEL MODE" item (menues.c, menu 200). Unlike the reset
// above this is not an exit path: it is entered straight from the menu with the
// game still running, so nothing here has been torn down and nothing will be.
// That is fine — a chip reset needs no DMA stop, no HSTX teardown, no audio
// stop, no SD unmount and no core1 hand-off. Only state that OUTLIVES the reset
// has to be dealt with, which is the two lines below. The config write does not
// happen here: the menu does it before calling (this file pulls in no engine
// headers). See duke_boot.h for how this differs from _exit()'s destination.
// ---------------------------------------------------------------------------
void __attribute__((noreturn)) duke_reboot_to_bootsel(void)
{
    printf("\nduke3d: bootsel\n");
    stdio_flush();

    // Same reason as in _exit(): the reset clears the PIO but not the pixels'
    // latched colours, so the VU meter would otherwise stay lit through the
    // whole BOOTSEL session.
    duke_leds_off();
    duke_wiipad_shutdown(); // see _exit()

    // Into the ROM bootloader, i.e. the RP2350 UF2 drive — not the resident
    // pico-bootLoader picker that a normal quit goes back to. Both arguments
    // zero: no activity-LED GPIO, and leave both USB MSD and PICOBOOT enabled.
    // pico_bootrom comes in transitively via hardware_watchdog, so this needs
    // no CMake change.
    reset_usb_boot(0, 0);
}

int main(void)

{
    setup_clocks();
#if DUKE_USB_CDC_STDIO
    // The console is USB CDC on the RP2350's own USB port (tusb_config.h). The
    // device must be up before stdio_init_all(): stdio_usb then pumps it from a
    // low-priority interrupt for the rest of the run. clk_usb is 48 MHz from
    // PLL_SYS here (DUKE_USB_ON_PLL_SYS).
    {
        const tusb_rhport_init_t dev_init = {
            .role = TUSB_ROLE_DEVICE,
            .speed = TUSB_SPEED_AUTO,
        };
        tusb_init(0, &dev_init);
    }
#endif
    stdio_init_all();
    // Mirror everything printed from here on to the DOS-style startup screen.
    // Registered before the first printf so the whole sequence is captured; the
    // text is buffered until the display comes up in _platform_init.
    duke_dostext_attach_stdio();
    sleep_ms(500);
    // Board name from the force-included cflags header's HW_CONFIG, so the
    // startup screen names the board it was actually built for. (A UART-less
    // board still shows all of this: duke_dostext mirrors stdout to HDMI.)
#if HW_CONFIG == 13
#define DUKE_BOARD_NAME "Murmulator M2"
#elif HW_CONFIG == 8
#define DUKE_BOARD_NAME "Adafruit Fruit Jam"
#elif HW_CONFIG == 2
#define DUKE_BOARD_NAME "Adafruit DVI + SD"
#elif HW_CONFIG == 15
#define DUKE_BOARD_NAME "Olimex RP2040-PICO-PC"
#elif HW_CONFIG == 17
#define DUKE_BOARD_NAME "Pico Computer 3"
#elif HW_CONFIG == 18
#define DUKE_BOARD_NAME "RP2350-PiZero, Liu PCB"
#else
#define DUKE_BOARD_NAME "unknown board"
#endif
    printf("\n\n=== pico-duke3D — %s ===\n", DUKE_BOARD_NAME);
    printf("clk_sys=%lu clk_hstx=%lu\n",
           (unsigned long)clock_get_hz(clk_sys),
           (unsigned long)clock_get_hz(clk_hstx));

    // Wii extension pad, as early as it can go: it needs nothing but clocks and
    // GPIO, and it MUST precede any codec access. On the Fruit Jam the TLV320
    // sits on the very same SDA/SCL, and an uninitialised SNES-Classic pad on
    // that bus holds SDA low so every DAC register write times out — audio dead.
    // duke_wiipad_init() clears the bus, quietens an attached pad and clears
    // again, all with the DAC held in reset; audio_i2s_setup() releases it, much
    // later and far downstream inside Duke3D_main(). Prints here are not lost:
    // duke_dostext has been recording since the first printf above.
    duke_wiipad_init();

    // PSRAM first, and only THEN the display. SetupPsram() drives the QMI in
    // direct mode with interrupts off, and XIP reads stall while DIRECT_CSR.EN
    // is set — if core1's scanout were already running, a flash fetch inside
    // that window would stall it past the HSTX DMA deadline. Nothing is lost by
    // waiting: the DOS console records into its character grid from the very
    // first printf, so duke_video_ensure_up() replays these lines the moment the
    // screen appears.
    duke_psram_init();

    // The SD card before the display as well: it holds the display mode (HDMI
    // or DVI) to start in (duke_settings.c), which duke_fatfs_init reads right
    // after the mount. Its own failures still reach the screen: duke_fatal
    // brings the display up itself, in the board's default mode when there is
    // no card, and in the stored mode for a missing folder or GRP.
    duke_fatfs_init();

    // From here on the boot log is on the HDMI output, which is the whole point:
    // everything after this — the GRP, the engine startup — can fail, and those
    // failures are what a user without a serial cable (or, on the Murmulator
    // M2, without a UART at all) could never see.
    duke_video_ensure_up();

    if (duke_psram_error()) duke_fatal("%s", duke_psram_error());

    static char arg0[] = "duke3d";
    static char *argv[] = { arg0, 0 };
    return Duke3D_main(1, argv);
}
