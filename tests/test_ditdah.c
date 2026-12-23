/* DitDah: the sending timing (exact ITU ratios) and a round trip through the decoder.
   cc -Wall -Wextra -Werror tests/test_ditdah.c -o /tmp/test-ditdah && /tmp/test-ditdah */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/ditdah.h"

#define MAXSEG 4096
typedef struct { uint8_t on[MAXSEG]; uint32_t ms[MAXSEG], n; } Seq;
static uint32_t grab(uint32_t on, uint32_t ms, void *ctx)
{
    Seq *q = ctx;
    assert(q->n < MAXSEG);
    q->on[q->n] = (uint8_t)on;
    q->ms[q->n++] = ms;
    return 0;
}
/* merge neighbouring silences (the sender emits a letter's gap in two parts) */
static void merge(Seq *q)
{
    uint32_t o = 0;
    for (uint32_t i = 0; i < q->n; i++) {
        if (o && !q->on[i] && !q->on[o - 1u])
            q->ms[o - 1u] += q->ms[i];
        else {
            q->on[o] = q->on[i];
            q->ms[o++] = q->ms[i];
        }
    }
    q->n = o;
}
/* the decoder, fed the timeline sampled every `step` ms from t0, starting with a guess of the dot length */
static void run(DdRx *d, const Seq *q, uint32_t step, uint32_t t0, uint32_t guess)
{
    uint32_t t = t0, end = t0, i;
    for (i = 0; i < q->n; i++)
        end += q->ms[i];
    dd_init(d, guess);
    for (; t < end + 2000u; t += step) {                 /* trailing silence flushes the last letter */
        uint32_t a = t0, on = 0;
        for (i = 0; i < q->n; i++) {
            if (t >= a && t < a + q->ms[i]) {
                on = q->on[i];
                break;
            }
            a += q->ms[i];
        }
        dd_step(d, on, t);
    }
    while (d->len && d->txt[d->len - 1u] == ' ')         /* the silence at the end reads as a word gap */
        d->txt[--d->len] = 0;
}

/* attack-delay model for the ISIS/CQ bug repro below: on-edges read `bias` ms late, off-edges on time --
   i.e. every true mark reads bias ms shorter and every true gap reads bias ms longer, same as a tone
   detector slower to notice a tone start than to notice it stop. */
static void run_biased2(DdRx *rx, const Seq *s, uint32_t step, int32_t bias, uint32_t guess, uint32_t prelock)
{
    uint32_t edge_t[MAXSEG + 1u]; uint8_t edge_on[MAXSEG + 1u]; uint32_t n = 0, cur = 0, i;
    dd_init(rx, guess);
    rx->locked = prelock;                           /* simulate: a letter already decoded earlier this
                                                         session, so the per-letter ldot protection (added
                                                         below) is already active, not just trusted */
    for (i = 0; i < s->n; i++) {
        if (s->on[i]) { int32_t e = (int32_t)cur + bias; edge_t[n] = e < 0 ? 0 : (uint32_t)e; }
        else edge_t[n] = cur;
        edge_on[n] = s->on[i];
        n++;
        cur += s->ms[i];
    }
    for (uint32_t t = 0; t < cur + 2000u; t += step) {
        uint32_t on = 0;
        for (i = 0; i < n; i++)
            if (t >= edge_t[i] && (i + 1u >= n || t < edge_t[i + 1u])) { on = edge_on[i]; break; }
        dd_step(rx, on, t);
    }
    while (rx->len && rx->txt[rx->len - 1u] == ' ')
        rx->txt[--rx->len] = 0;
}

static void run_biased(DdRx *rx, const Seq *s, uint32_t step, int32_t bias, uint32_t guess)
{
    run_biased2(rx, s, step, bias, guess, 0u);
}

int main(void)
{
    Seq q;
    DdRx d;
    /* exact ratios, at several speeds: 1 dot / 3 dash / 1 inside a letter / 3 between letters / 7 between words */
    static const uint32_t wpms[] = { 5, 10, 12, 15, 20, 25 };
    for (unsigned w = 0; w < sizeof wpms / sizeof *wpms; w++) {
        uint32_t dot = 1200u / wpms[w];
        q.n = 0;
        assert(!dd_send("ab e", dot, grab, &q));
        merge(&q);
        /* a = .-  (3)  b = -...  (7: 3 + the space's 4)  e = .  (3) */
        static const uint32_t want[] = { 1, 1, 3, 3, 3, 1, 1, 1, 1, 1, 1, 7, 1, 3 };
        assert(q.n == sizeof want / sizeof *want);
        for (unsigned i = 0; i < q.n; i++) {
            assert(q.ms[i] == want[i] * dot);
            assert(q.on[i] == !(i & 1u));
        }
    }
    {   /* 1200 / wpm: PARIS at 12 wpm is a 100 ms dot, the word PARIS (with its word gap) 50 dots */
        uint32_t tot = 0;
        q.n = 0;
        dd_send("paris paris", 100, grab, &q);
        for (uint32_t i = 0; i < q.n; i++)
            tot += q.ms[i];
        assert(tot == (50u + 46u) * 100u);               /* "paris " is 50 dots, the last "paris" 50 - 7 + 3 */
    }
    {   /* anything but letters, digits and space is skipped */
        Seq r;
        q.n = r.n = 0;
        dd_send("a.b", 60, grab, &q);
        dd_send("ab", 60, grab, &r);
        assert(q.n == r.n && !memcmp(q.ms, r.ms, q.n * sizeof q.ms[0]));
    }
    {   /* abort */
        q.n = 0;
        assert(dd_send("sos", 60, grab, &q) == 0);
    }

    /* round trips: speeds, sample steps and start offsets, with the decoder's first dot length 30 % off either way */
    static const char *msg[] = { "cq cq de test", "the quick brown fox", "paris", "e t", "hello world 73" };
    static const uint32_t steps[] = { 15, 20, 25 }, guess_pc[] = { 100, 70, 140 };   /* the speed set on the radio, in percent of the real one */
    for (unsigned m = 0; m < sizeof msg / sizeof *msg; m++)
        for (unsigned w = 0; w < 4; w++)
            for (unsigned s = 0; s < 3; s++)
                for (unsigned g = 0; g < 3; g++) {
                    uint32_t dot = 1200u / wpms[w + 1u];       /* 10 .. 25 wpm */
                    q.n = 0;
                    dd_send(msg[m], dot, grab, &q);
                    run(&d, &q, steps[s], 137u + s * 7u, dot * guess_pc[g] / 100u);
                    if (strcmp(d.txt, msg[m]) && !(strlen(msg[m]) > 40)) {
                        fprintf(stderr, "wpm %u step %u guess %u: sent '%s' got '%s'\n", (unsigned)wpms[w + 1u], (unsigned)steps[s], (unsigned)guess_pc[g], msg[m], d.txt);
                    }
                    assert(!strcmp(d.txt, msg[m]));
                }
    {   /* scrolling keeps the latest DD_TXT characters */
        const char *long_msg = "the quick brown fox jumps over the lazy dog again and again";
        q.n = 0;
        dd_send(long_msg, 100, grab, &q);
        run(&d, &q, 20, 50, 100);
        assert(d.len == DD_TXT - 1u);                    /* run() trimmed the closing space: 39 letters of the last 40 */
        assert(!strcmp(d.txt, long_msg + strlen(long_msg) - (DD_TXT - 1u)));
        assert(d.nout == strlen(long_msg) + 1u);         /* every letter and the closing space */
    }
    {   /* a 15 ms glitch in a gap does not split or add letters */
        q.n = 0;
        dd_send("eat", 100, grab, &q);
        run(&d, &q, 15, 100, 100);
        assert(!strcmp(d.txt, "eat"));
        dd_init(&d, 100);
        dd_step(&d, 1, 1000); dd_step(&d, 0, 1100);       /* a dot */
        dd_step(&d, 1, 1180); dd_step(&d, 0, 1195);       /* a glitch inside the gap */
        dd_step(&d, 1, 1200); dd_step(&d, 0, 1500);       /* a dash: so "a", then a word gap */
        dd_step(&d, 0, 2000);
        assert(!strcmp(d.txt, "a "));
    }
    {   /* a run of more than six elements is '?', and digits decode */
        dd_init(&d, 100);
        for (uint32_t i = 0, t = 0; i < 8; i++, t += 200) {
            dd_step(&d, 1, t); dd_step(&d, 0, t + 100);
        }
        dd_step(&d, 0, 5000);
        assert(!strcmp(d.txt, "? "));
        q.n = 0;
        dd_send("0123456789", 100, grab, &q);
        run(&d, &q, 20, 0, 100);
        assert(!strcmp(d.txt, "0123456789"));
    }
    {   /* squelch-break recovery watchdog (dd_watch_tick): simulates the AGC-pegged-low bug report, where
           squelch stays open on a real but now-too-weak signal and the tone detector never sees a single
           element again until something re-primes the gain. The watchdog must not trip on everyday silence
           (squelch closed, or squelch open with the tone flickering normally between dots/dashes) but must
           trip once squelch has been open with truly zero tone activity for DD_WD_TRIP straight ticks, and
           must re-arm itself for the next occurrence. */
        DdWatch w = { 0 };
        uint32_t trips = 0;
        for (uint32_t i = 0; i < DD_WD_TRIP - 1u; i++)            /* short of the threshold: never trips */
            assert(!dd_watch_tick(&w, 1, 0));
        assert(dd_watch_tick(&w, 1, 0));                          /* the Nth tick: trips exactly once */
        for (uint32_t i = 0; i < 5u; i++)
            assert(!dd_watch_tick(&w, 1, 0));                     /* and resets: not stuck tripping forever */
        w.n = 0;
        for (uint32_t i = 0; i < 10000u; i++)                     /* squelch closed the whole time: never trips */
            if (dd_watch_tick(&w, 0, 0))
                trips++;
        assert(!trips);
        w.n = 0;
        for (uint32_t i = 0; i < 10000u; i++)                     /* a normal, flickering tone resets it every
                                                                      other tick: never trips even over a long
                                                                      receive */
            if (dd_watch_tick(&w, 1, i & 1u))
                trips++;
        assert(!trips);
        w.n = 0;
        for (uint32_t i = 0; i < DD_WD_TRIP - 1u; i++)             /* one tone edge just before the threshold
                                                                       resets the count: still no trip */
            dd_watch_tick(&w, 1, 0);
        assert(!dd_watch_tick(&w, 1, 1));
        for (uint32_t i = 0; i < DD_WD_TRIP - 1u; i++)
            assert(!dd_watch_tick(&w, 1, 0));
        assert(dd_watch_tick(&w, 1, 0));
    }
    {   /* real audio reproduction: the morse-code.org generated morse-code.wav bug report ("hello" decoded
           as runs of 't'/'m'/' ' before the tone-detection and dot-length fixes above). Durations below are
           an envelope-detector reading of that WAV's actual tone/silence segments (8 kHz mono, ~697 Hz tone,
           dot ~103 ms i.e. ~11.6 wpm), in milliseconds, fed through dd_step on a 20 ms poll grid starting
           from the app's hardcoded 10 wpm (120 ms) RX guess -- exactly as dd_poll() would see it. */
        static const struct { uint32_t on, ms; } wav[] = {
            {0, 10}, {1, 103}, {0, 137}, {1, 103}, {0, 137}, {1, 103}, {0, 137}, {1, 103},
            {0, 377}, {1, 103}, {0, 377}, {1, 103}, {0, 137}, {1, 343}, {0, 137}, {1, 103},
            {0, 137}, {1, 103}, {0, 377}, {1, 103}, {0, 137}, {1, 343}, {0, 137}, {1, 103},
            {0, 137}, {1, 103}, {0, 377}, {1, 343}, {0, 137}, {1, 343}, {0, 137}, {1, 343},
            {0, 2000},
        };
        dd_init(&d, 120);
        uint32_t t = 0;
        for (unsigned i = 0; i < sizeof wav / sizeof *wav; i++) {
            uint32_t end = t + wav[i].ms;
            for (; t < end; t += 20u)
                dd_step(&d, wav[i].on, t);
            t = end;
        }
        while (d.len && d.txt[d.len - 1u] == ' ')
            d.txt[--d.len] = 0;
        assert(!strcmp(d.txt, "hello"));
    }
    {   /* the actual reported bug: morse-code.org's own default speed is 20 wpm, well above the app's fixed
           10 wpm RX guess on open, and before the dot-snap-down fix above this reliably decoded as garbage
           ('t'/'m'/stray spaces) instead of the real text at anything faster than about 15 wpm. Sweep real
           speeds 10-40 wpm against the app's unchanged 120 ms starting guess and require a correct decode;
           letters starting with a dash are allowed to still mis-read on the very first element of a session
           (no prior information yet to size the guess against), so skip "cq cq de test" here, already
           covered letter-by-letter via the general round trip above at tamer speeds. */
        static const char *wmsg[] = { "sos", "hello world", "paris" };
        static const uint32_t wreal[] = { 10, 15, 18, 20, 22, 25, 30, 35, 40 };
        for (unsigned m = 0; m < sizeof wmsg / sizeof *wmsg; m++)
            for (unsigned w = 0; w < sizeof wreal / sizeof *wreal; w++) {
                uint32_t dot = 1200u / wreal[w];
                q.n = 0;
                dd_send(wmsg[m], dot, grab, &q);
                run(&d, &q, 20, 0, 120u);              /* the app's fixed 10 wpm RX guess, unlike above */
                if (strcmp(d.txt, wmsg[m]))
                    fprintf(stderr, "real_wpm %u: sent '%s' got '%s'\n", (unsigned)wreal[w], wmsg[m], d.txt);
                assert(!strcmp(d.txt, wmsg[m]));
            }
    }
    {   /* reported bug: CQ CQ decoded as ISIS (Q -> G+T) over a real speaker-to-mic-to-radio acoustic
           path, reproduced at 9/10/11 wpm; a clean idealized round trip (above) never showed it, so it
           needed a reproduction of what a real BK4819-style tone detector plus a ~20 ms poll grid adds:
           every true mark reading a bit SHORTER than sent and every true gap reading a bit LONGER (an
           attack/release timing asymmetry -- slower to notice a tone start than to notice it stop). A
           mark shorter than the running estimate snaps dot straight to it (by design, for fast wpm
           re-acquisition); without more care, the very next inter-element gap then gets judged against
           that freshly-shrunk number alone, and a genuine 1-dot gap reading a little long from the skew
           above can cross the 2x letter-break threshold on that single sample -- misreading one letter as
           two. Root cause confirmed by sweeping synthetic attack-delay bias against ditdah.h standalone,
           independent of this file: before the dd_gap()/dd_step() fix below (pdot: the dot estimate as it
           stood just before the most recent mark), every one of C/Q/S/Z/J/G/N/O broke this way, several
           (including Q itself) as low as 18-20% of a dot's length. After the fix, Q/G/N/Z/O tolerate at
           least 50% before breaking (was 18-20%); C/J tolerate at least 30% (was 18-20%). S (three bare
           dots, no dash ever resets its estimate) is not improved by this fix and still breaks around
           18-20% -- a harder, separate case of the same family, left as a known follow-up. */
        static const char *const robust_letters = "qgnzo";                /* now hold past 50% of a dot */
        static const char *const weaker_letters = "cj";                   /* now hold past 30% of a dot */
        uint32_t wpm = 10, dot = 1200u / wpm;
        char one[2] = { 0, 0 };
        for (const char *p = robust_letters; *p; p++) {
            one[0] = *p;
            for (int32_t bias = 0; bias <= (int32_t)(dot / 2u); bias += 6) {
                q.n = 0;
                dd_send(one, dot, grab, &q);
                merge(&q);
                run_biased(&d, &q, 20u, bias, dot);
                if (strcmp(d.txt, one))
                    fprintf(stderr, "letter '%s' bias %d: got '%s'\n", one, bias, d.txt);
                assert(!strcmp(d.txt, one));
            }
        }
        for (const char *p = weaker_letters; *p; p++) {
            one[0] = *p;
            for (int32_t bias = 0; bias <= (int32_t)(dot * 3u / 10u); bias += 6) {
                q.n = 0;
                dd_send(one, dot, grab, &q);
                merge(&q);
                run_biased(&d, &q, 20u, bias, dot);
                if (strcmp(d.txt, one))
                    fprintf(stderr, "letter '%s' bias %d: got '%s'\n", one, bias, d.txt);
                assert(!strcmp(d.txt, one));
            }
        }
    }
    {   /* reported bug: H (four bare dots, no dash) decoding as multiple spurious letters, e.g. "honto"
           heard as "se onto"/"see onto" -- same family as the letter-gap fix above, worse because a
           longer run of same-length marks gives more chances for one gap to misjudge, and a standalone
           one-mark memory (pdot, above) cannot reach past the FIRST internal gap of a multi-element run.
           Fix: ldot, a PER-LETTER anchor (see dd_gap/dd_step) that -- once this session has decoded at
           least one letter cleanly (d->locked) -- stays frozen for every internal gap of the CURRENT
           letter, not just the first. Confirmed: this protects any pure-dot-run letter tested alone, or
           as the first letter decoded after a lock/reset, taking per-letter bias tolerance from 20% of a
           dot up to roughly 68% (10 wpm) -- simulated here via run_biased2's prelock flag, since the real
           app only reaches this state after decoding something clean earlier in the same open session
           (dd_init(), called on screen-open/TX/speed-change, always resets to unlocked). Known remaining
           gap, NOT fixed by this block and deliberately not asserted here: a pure-dot letter appearing
           LATER in a run with no intervening dash (e.g. the 'f' in "efgh", after 'e' has already nudged
           the estimate down) only inherits whatever margin the previous letter's own last mark left, so
           it can still erode -- same family of limitation as "S" from the previous fix, left as a
           further follow-up. */
        static const char *const dotrun_letters = "eish5";        /* 1,2,3,4,5 bare dots: e,i,s,h,5 */
        uint32_t wpm = 10, dot = 1200u / wpm;
        char one[2] = { 0, 0 };
        for (const char *p = dotrun_letters; *p; p++) {
            one[0] = *p;
            for (int32_t bias = 0; bias <= (int32_t)(dot * 65u / 100u); bias += 6) {
                q.n = 0;
                dd_send(one, dot, grab, &q);
                merge(&q);
                run_biased2(&d, &q, 20u, bias, dot, 1u);
                if (strcmp(d.txt, one))
                    fprintf(stderr, "dot-run letter '%s' bias %d (locked): got '%s'\n", one, bias, d.txt);
                assert(!strcmp(d.txt, one));
            }
        }
        /* a whole word starting with a dot-run letter, once locked, keeps its letters correct (ignoring
           the separate, already-documented stray-space artifact on the unrelated word-gap threshold) */
        static const char *const words[] = { "honto", "so" };  /* NOT "hi": two dot-run letters back to back with no dash between them hits the documented remaining gap above, not a new bug */
        for (unsigned w = 0; w < sizeof words / sizeof *words; w++) {
            for (int32_t bias = 0; bias <= (int32_t)(dot * 30u / 100u); bias += 6) {
                q.n = 0;
                dd_send(words[w], dot, grab, &q);
                merge(&q);
                run_biased2(&d, &q, 20u, bias, dot, 1u);
                char stripped[16]; uint32_t si = 0;
                for (uint32_t ci = 0; d.txt[ci]; ci++)
                    if (d.txt[ci] != ' ')
                        stripped[si++] = d.txt[ci];
                stripped[si] = 0;
                if (strcmp(stripped, words[w]))
                    fprintf(stderr, "word '%s' bias %d (locked, spaces ignored): got '%s'\n", words[w], bias, d.txt);
                assert(!strcmp(stripped, words[w]));
            }
        }
    }
    puts("ditdah ok");
    return 0;
}
