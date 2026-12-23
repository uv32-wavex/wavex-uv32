/* DitDah core: Morse timing for sending and an envelope decoder for receiving. Plain C, no register or
   screen access, so the radio firmware and tests/test_ditdah.c include the very same code.
   Both directions use morse_tab (src/morse.h), the table of the Morse practice tool.
   ITU timing in units of one dot: dot 1, dash 3, gap inside a letter 1, between letters 3, between words 7;
   one dot lasts 1200 / wpm milliseconds (PARIS). */
#ifndef WAVEX_DITDAH_H
#define WAVEX_DITDAH_H
#include <stdint.h>
#include "morse.h"

/* Sending: calls cb(1, ms, ctx) for a tone and cb(0, ms, ctx) for a silence, in order, for the letters
   a-z (A-Z) and digits of s and a space for a word gap; anything else is skipped. A silence after a letter
   comes in two parts (1 dot after its last element, 2 more), a space adds 4: 1 + 2 + 4 = 7 between words.
   cb returns non-zero to stop; dd_send returns 1 then, else 0. */
typedef uint32_t (*DdCb)(uint32_t on, uint32_t ms, void *ctx);
static uint32_t dd_send(const char *s, uint32_t dot, DdCb cb, void *ctx)
{
    for (; *s; s++) {
        uint32_t c = (uint8_t)*s, v, n;
        if (c == ' ') {
            if (cb(0, dot * 4u, ctx))
                return 1;
            continue;
        }
        v = c >= 'a' && c <= 'z' ? morse_tab[c - 'a'] : c >= 'A' && c <= 'Z' ? morse_tab[c - 'A']
            : c >= '0' && c <= '9' ? morse_tab[26u + c - '0'] : 0;
        n = v & 7u;
        for (uint32_t i = 0; i < n; i++)
            if (cb(1, (v & (0x80u >> i)) ? dot * 3u : dot, ctx) || cb(0, dot, ctx))
                return 1;
        if (n && cb(0, dot * 2u, ctx))
            return 1;
    }
    return 0;
}

/* Receiving: dd_step is given the tone state (1 = Morse tone heard) and a clock in ms every 20 ms or so.
   A pulse of two dots or more is a dash. The dot length follows the pulses heard, as vo_step() (the VOR
   ident reader) tracks its own dot: a mark shorter than the estimate can only be a dot, so the estimate
   snaps down to it; a dash moves the estimate a quarter of the way to a third of its length. This
   recovers quickly when the real speed is faster than the starting guess.
   A silence of 2 dots ends a letter, of 5 dots a word. Pulses under a third of the dot estimate are noise.
   The text (latest DD_TXT characters, '?' for what is not a letter) is in txt; nout counts every
   character put there. */
#define DD_TXT 40u
typedef struct DdRx {
    uint32_t t_on, t_end, dot, pdot, ldot, nout;
    uint8_t on, code, len, locked;
    char txt[DD_TXT + 1];
} DdRx;
static void dd_init(DdRx *d, uint32_t dot)
{
    uint8_t *p = (uint8_t *)d;
    for (uint32_t i = 0; i < sizeof *d; i++)
        p[i] = 0;
    d->dot = d->pdot = d->ldot = dot;
}
static void dd_put(DdRx *d, char c)
{
    if (d->len == DD_TXT) {
        for (uint32_t i = 1; i < DD_TXT; i++)
            d->txt[i - 1u] = d->txt[i];
        d->len--;
    }
    d->txt[d->len++] = c;
    d->txt[d->len] = 0;
    d->nout++;
}
static void dd_gap(DdRx *d, uint32_t now)           /* the silence so far may have ended a letter or a word */
{
    /* A letter ends after 2 dots of silence, counted against the largest of three estimates, so a single
       short mark or a run of dots cannot end it early: dot (snaps down to any short mark), pdot (dot just
       before the last mark) and ldot (the dot that began this letter, kept for all its gaps). Until a
       letter has decoded, ldot is trusted as is; afterwards it also keeps the larger of dot and pdot.
       A pure dot-run letter that follows another can still split. A word ends after 5 dots of silence. */
    uint32_t g = now - d->t_end;
    uint32_t pm = d->dot > d->pdot ? d->dot : d->pdot;
    uint32_t lth = pm > d->ldot ? pm : d->ldot;
    if (d->code && g >= lth * 2u) {
        char c = '?';
        for (uint32_t i = 0; i < 36u && d->code != 0xFFu; i++) {
            uint32_t n = morse_tab[i] & 7u;
            if (((1u << n) | (morse_tab[i] >> (8u - n))) == d->code)
                c = (char)(i < 26u ? 'a' + i : '0' + i - 26u);
        }
        dd_put(d, c);
        d->code = 0;
        d->locked = 1;                              /* a letter has decoded: ldot now keeps a margin */
    }
    if (!d->code && d->len && d->txt[d->len - 1u] != ' ' && g >= d->dot * 5u)
        dd_put(d, ' ');
}
static void dd_step(DdRx *d, uint32_t on, uint32_t now)
{
    uint32_t p, dash, tgt, old_dot;
    if (on == d->on) {
        if (!on)
            dd_gap(d, now);
        return;
    }
    if (on) {
        dd_gap(d, now);
        d->on = 1;
        d->t_on = now;
        return;
    }
    d->on = 0;
    p = now - d->t_on;
    if (p * 3u < d->dot)                            /* noise */
        return;
    dash = p >= d->dot * 2u;
    tgt = dash ? (p * 171u) >> 9 : p;                /* p / 3 without a divide */
    old_dot = d->dot;
    if (!dash && p < d->dot)
        d->dot = p;                                 /* shorter than our guess: it can only be a real dot, snap to it */
    else
        d->dot = (d->dot * 3u + tgt + 2u) >> 2;
    if (d->dot < 30u)
        d->dot = 30;
    if (d->dot > 300u)
        d->dot = 300;
    d->pdot = old_dot;                              /* what dot was just before this mark, for dd_gap's letter threshold */
    if (!d->code)                                   /* first mark of a letter: anchor ldot for this letter */
        d->ldot = !d->locked ? d->dot : (d->dot > old_dot ? d->dot : old_dot);
    d->code = d->code >= 64u ? 0xFFu : (uint8_t)(((d->code ? d->code : 1u) << 1) | dash);   /* more than 6 elements: not a letter */
    d->t_end = now;
}

/* Squelch-break watchdog: a trip counter with no register or screen access, so tests/test_ditdah.c runs it
   too. After a strong interferer the chip's AGC gain can stay low and starve the tone detector (see
   rf_agc_reprime() in src/main.c). listen() already re-primes the gain when a strong carrier vanishes;
   this is DitDah's backstop for squelch staying open with no tone element at all.
   Call dd_watch_tick(w, squelch_open, tone_now) once per dd_poll() call (every main-loop pass). It returns 1
   on the tick the watchdog trips, after DD_WD_TRIP calls with squelch open and no tone, and starts over
   then and whenever squelch closes or a tone element is seen. */
#define DD_WD_TRIP 1000u                             /* about 2 s at 2-3 ms a call */
typedef struct DdWatch { uint32_t n; } DdWatch;
static uint32_t dd_watch_tick(DdWatch *w, uint32_t squelch_open, uint32_t tone_now)
{
    if (!squelch_open || tone_now) {
        w->n = 0;
        return 0;
    }
    if (++w->n < DD_WD_TRIP)
        return 0;
    w->n = 0;
    return 1;
}
#endif
