/* Six transmit power levels, 0.1 W to Max, as register 0x36 values per band (bias in the top
 * byte, gain below). Measured on one UV-32 (4819 chip) with the battery 72 % or more charged, through 30 + 40 dB of
 * attenuators (loss measured at each frequency) into a tinySA, at 144, 151.82, 220, 433 and 462 MHz.
 * Each radio moves them by its own factory calibration (pl_cal): Max is its factory High.
 * Frequencies are in 10 Hz units, as everywhere in main.c. */
#ifndef WAVEX_POWER_LEVELS_H
#define WAVEX_POWER_LEVELS_H
#include <stdint.h>
#define PL_N  6u                                   /* 0.1W 0.5W 1W 2.5W 5W Max */
#define PL_MAX 5u                                  /* the radio's factory High */
#define PL_1W 2u                                   /* the default, and the cap wherever power is forced low */
static const char *const pl_name[PL_N] = { "0.1W", "0.5W", "1W", "2.5W", "5W", "Max" };
/* Bias (top byte of register 0x36) for 0.1W to 5W, measured on the test radio. Rows: 136-148 MHz (measured at 144),
 * 148-197 (151.82, MURS), 197-330 (220), 330-450 (433), 450-520 (462). Gain D7, except 0.1W and 0.5W on 220 (C7).
 * Max is not here: it is the radio's factory High. See docs/POWERLEVELS.md. */
static const uint8_t pl_bias[5][PL_N - 1u] = {
    { 0x48, 0x5B, 0x67, 0x7F, 0xA0 },
    { 0x46, 0x58, 0x65, 0x80, 0xA0 },
    { 0x00, 0x5C, 0x73, 0xA3, 0xE1 },
    { 0x41, 0x59, 0x69, 0x91, 0xC4 },
    { 0x3F, 0x53, 0x63, 0x86, 0xB6 },
};
static inline uint32_t pl_band(uint32_t f)          /* the nearest measured row */
{
    return f < 14800000u ? 0u : f < 19700000u ? 1u : f < 33000000u ? 2u : f < 45000000u ? 3u : 4u;
}
/* Register 0x36 for level lvl at f on a radio whose factory power table gives Low bias lo and High bias hi there
 * (0 = not known). The measured bias, moved by how far this radio's Low is from the test radio's (0x73; 0x84 on 220).
 * Max, and any level that would reach the High bias, is the factory High itself (gain FF, as 9.0 sends High): so
 * gain FF means Max. Without a table: the measured values, and 9.0's own fallback High 0xC8FF as the top. */
static inline uint32_t pl_cal(uint32_t lvl, uint32_t f, uint32_t lo, uint32_t hi)
{
    uint32_t b = pl_band(f), ref = b == 2u ? 0x84u : 0x73u;
    int32_t bias;
    if (!hi)
        hi = 0xC8u;
    if (lvl < PL_MAX) {
        bias = (int32_t)pl_bias[b][lvl] + (int32_t)(lo ? lo : ref) - (int32_t)ref;
        if (bias < (int32_t)hi)
            return (uint32_t)(bias < 0 ? 0 : bias) << 8 | (b == 2u && lvl < 2u ? 0xC7u : 0xD7u);
    }
    return hi << 8 | 0xFFu;
}
static inline uint32_t pl_used(uint32_t lvl, uint32_t f, uint32_t lo, uint32_t hi)   /* the level that really goes out */
{
    return (pl_cal(lvl, f, lo, hi) & 0xFFu) == 0xFFu ? PL_MAX : lvl;
}
static inline uint32_t pl_from_old(uint32_t old)     /* 8.5e Low / Mid / High (0-2), also a channel's own power */
{
    return (uint8_t)"\2\3\5\2"[old & 3u];             /* Low 1W, Mid 2.5W, High Max */
}
static inline uint32_t pl_cap(uint32_t lvl)          /* forced low: never above 1W, never raised */
{
    return lvl < PL_1W ? lvl : PL_1W;
}
#endif
