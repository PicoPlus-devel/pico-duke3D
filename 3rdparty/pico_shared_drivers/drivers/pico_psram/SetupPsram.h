#ifndef SETUP_PSRAM_H
#define SETUP_PSRAM_H

#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

// Initialize the APS6404-style QSPI PSRAM on the RP2350 QMI chip-select 1.
// On success the PSRAM is memory-mapped (cached) at 0x11000000, with a
// non-cached alias at 0x15000000, and the window is writable.
// Returns the detected size in bytes (1/2/4/8 MiB), or 0 if no PSRAM found.
// Upstream declares this in PicoPlusPsram.h; this header is local to the
// trimmed vendored copy (see CMakeLists.txt).
int32_t SetupPsram(int psramCS);

// The pin a Pimoroni Pico Plus 2 (and the other RP2350B boards with PSRAM on
// the board) uses for the PSRAM chip select.
#define PSRAM_FALLBACK_CS_PIN 47

// " or 47" when SetupPsramWithFallback() tried GPIO 47 after psramCS, for
// messages of the form "No PSRAM found on GPIO %d%s".
#define PSRAM_FALLBACK_TEXT(psramCS) \
    ((psramCS) != PSRAM_FALLBACK_CS_PIN ? " or 47" : "")

// SetupPsram() on psramCS; when no PSRAM answers there, try GPIO 47 too. A
// board configured for PSRAM on another pin (GPIO 8 on the Murmulator M2 and
// the Olimex RP2040-PICO-PC) then still finds the PSRAM of a Pico Plus 2
// fitted in place of the Pico 2. This is the retry upstream does in the
// PicoPlusPsram constructor. Returns what SetupPsram() returns; *foundCS (may
// be NULL) gets the pin the PSRAM answered on, or psramCS when none did.
static inline int32_t SetupPsramWithFallback(int psramCS, int *foundCS)
{
    int cs = psramCS;
    int32_t size = SetupPsram(psramCS);
    if (size <= 0 && psramCS != PSRAM_FALLBACK_CS_PIN)
    {
        printf("No PSRAM found at GPIO %d. Retrying PSRAM setup on GPIO %d...\n",
               psramCS, PSRAM_FALLBACK_CS_PIN);
        size = SetupPsram(PSRAM_FALLBACK_CS_PIN);
        if (size > 0)
        {
            cs = PSRAM_FALLBACK_CS_PIN;
        }
    }
    if (foundCS)
    {
        *foundCS = cs;
    }
    return size;
}

#ifdef __cplusplus
}
#endif

#endif // SETUP_PSRAM_H
