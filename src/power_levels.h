/* Six transmit power levels, 0.1 W to 10 W, as register 0x36 values per band (bias in the top
 * byte, gain below). Measured on one UV-32 (4819 chip) with the battery 72 % or more charged, through 30 + 40 dB of
 * attenuators (loss measured at each frequency) into a tinySA, at 144, 151.82, 220, 433 and 462 MHz:
 * other radios will be close, not exact.
 * Frequencies are in 10 Hz units, as everywhere in main.c. */
#ifndef WAVEX_POWER_LEVELS_H
#define WAVEX_POWER_LEVELS_H
#include <stdint.h>
#define PL_N  6u                                   /* 0.1W 0.5W 1W 2.5W 5W 10W */
#define PL_1W 2u                                   /* the default, and the cap wherever power is forced low */
static const char *const pl_name[PL_N] = { "0.1W", "0.5W", "1W", "2.5W", "5W", "10W" };
/* rows: 136-148 MHz (measured at 144), 148-197 (151.82, MURS), 197-330 (220), 330-450 (433), 450-520 (462).
 * 10W is each band's highest output on the test radio (no band reached 10 W); see docs/POWERLEVELS.md. */
static const uint16_t pl_tab[5][PL_N] = {
    { 0x48D7, 0x5BD7, 0x67D7, 0x7FD7, 0xA0D7, 0xC0D7 },
    { 0x46D7, 0x58D7, 0x65D7, 0x80D7, 0xA0D7, 0xFFD7 },
    { 0x00C7, 0x5CC7, 0x73D7, 0xA3D7, 0xE1D7, 0xFFC7 },
    { 0x41D7, 0x59D7, 0x69D7, 0x91D7, 0xC4D7, 0xFFD7 },
    { 0x3FD7, 0x53D7, 0x63D7, 0x86D7, 0xB6D7, 0xF8FF },
};
static inline uint32_t pl_band(uint32_t f)          /* the nearest measured band */
{
    return f < 14800000u ? 0u : f < 19700000u ? 1u : f < 33000000u ? 2u : f < 45000000u ? 3u : 4u;
}
static inline uint32_t pl_reg(uint32_t lvl, uint32_t f)
{
    return pl_tab[pl_band(f)][lvl < PL_N ? lvl : PL_1W];
}
static inline uint32_t pl_from_old(uint32_t old)     /* 8.5e Low / Mid / High (0-2), also a channel's own power */
{
    return old == 1u ? 3u : old == 2u ? 5u : PL_1W;  /* Low 1W, Mid 2.5W, High 10W */
}
static inline uint32_t pl_cap(uint32_t lvl)          /* forced low: never above 1W, never raised */
{
    return lvl < PL_1W ? lvl : PL_1W;
}
static inline uint32_t pl_old(uint32_t lvl)          /* back to 8.5e's Low / Mid / High, for older builds */
{
    return lvl <= PL_1W ? 0u : lvl == 3u ? 1u : 2u;
}
static inline uint32_t pl_word_level(uint32_t w, uint32_t old_txp)   /* the saved word (1-6), if the old Low / Mid / High */
{                                                                    /* still matches it; else 8.5e's setting wins */
    return w >= 1u && w <= PL_N && pl_old(w - 1u) == old_txp ? w - 1u : pl_from_old(old_txp);
}
#endif
