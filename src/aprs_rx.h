/* Receive-only AX.25 / APRS framing. Plain C, no register or screen access, so the radio firmware and
   tests/test_aprs_rx.c include the very same code. It undoes what ap_byte() in src/main.c does on the
   way out: NRZI, bit stuffing, HDLC flags and the X.25 check. The bits come from the radio chip's data
   modem (raw, as they are on the air); damaged frames are counted and dropped, never shown. */
#ifndef WAVEX_APRS_RX_H
#define WAVEX_APRS_RX_H
#include <stdint.h>
#define AX_MAX 330u
typedef struct AxRx {
    uint32_t good, bad, flags;
    uint16_t len, fl, badlen;            /* bytes in buf; length of the frame that is ready; of the last one that failed its check */
    uint8_t prev, ones, cur, nbits, inframe, ready, over, done;   /* done: a frame ended (good or bad): the modem may be set up again */
    uint8_t buf[AX_MAX];
} AxRx;
static uint32_t ax_crc(const uint8_t *p, uint32_t n)       /* X.25: 0xF0B8 over a frame that includes its check */
{
    uint32_t crc = 0xFFFFu;
    for (uint32_t i = 0; i < n; i++) {
        crc ^= p[i];
        for (uint32_t k = 0; k < 8u; k++)
            crc = (crc & 1u) ? (crc >> 1) ^ 0x8408u : crc >> 1;
    }
    return crc;
}
static void ax_reset(AxRx *a) { a->len = 0; a->cur = a->nbits = a->ones = a->over = 0; }
static void ax_flag(AxRx *a)
{
    /* the flag's leading 0 and six 1s were taken as data: a frame ends on a byte border when 7 bits are left */
    if (a->inframe && a->len >= 18u) {             /* under 18 bytes cannot be a frame: noise, not counted */
        a->done = 1;
        if (a->nbits == 7u && !a->over && ax_crc(a->buf, a->len) == 0xF0B8u) {
            if (!a->ready) {
                a->fl = a->len - 2u;       /* without the check */
                a->ready = 1;
            }
            a->good++;
        } else {
            a->bad++;
            a->badlen = a->len;
        }
    }
    a->flags++;
    a->inframe = !a->ready;                /* while a frame waits to be read, the next one is skipped */
    if (!a->ready) ax_reset(a);
}
/* One bit as the modem hands it over (raw, before NRZI). A frame that is ready stays in buf (fl bytes)
   until the caller clears `ready`; frames that end meanwhile are counted but not kept. */
static void ax_bit(AxRx *a, uint32_t raw)
{
    uint32_t bit = (raw & 1u) == a->prev;
    a->prev = (uint8_t)(raw & 1u);
    if (a->ready) {                        /* buf is the caller's until it is read: count flags only */
        a->ones = bit ? (uint8_t)(a->ones < 9u ? a->ones + 1u : 9u) : 0;
        return;
    }
    if (bit) {
        if (a->ones < 9u) a->ones++;
        if (a->ones >= 7u) { a->inframe = 0; ax_reset(a); a->ones = 7; return; }   /* abort / idle */
    } else {
        uint32_t n = a->ones;
        a->ones = 0;
        if (n == 6u) { ax_flag(a); return; }
        if (n == 5u) return;               /* a stuffed 0 */
    }
    if (!a->inframe) return;
    a->cur = (uint8_t)((a->cur >> 1) | (bit << 7));
    if (++a->nbits == 8u) {
        if (a->len < AX_MAX) a->buf[a->len++] = a->cur; else a->over = 1;
        a->nbits = 0;
    }
}
static uint32_t ax_addr(const uint8_t *f, char *o)         /* "CALL-n" from 7 shifted bytes; returns its length */
{
    uint32_t n = 0, s = (f[6] >> 1) & 15u;
    for (uint32_t i = 0; i < 6u; i++) {
        char c = (char)(f[i] >> 1);
        if (c > ' ' && c < 127) o[n++] = c;
    }
    if (s) { o[n++] = '-'; if (s >= 10u) { o[n++] = '1'; s -= 10u; } o[n++] = (char)('0' + s); }
    return n;
}
/* Where the information field starts in a UI frame (the frame without its check), or 0 when it is not a UI frame. */
static uint32_t ax_info(const uint8_t *f, uint32_t n)
{
    uint32_t p = 14;
    if (n < 16u) return 0;
    while (!(f[p - 1u] & 1u) && p + 7u <= n && p < 14u + 56u) p += 7u;
    if (!(f[p - 1u] & 1u) || p + 2u > n || f[p] != 3u) return 0;
    return p + 2u;
}
/* "SRC>DST,DIGI*:info" into out (size max, text ends in 0). Returns the start of the info in out, or 0
   when the frame is not a UI frame. */
static uint32_t ax_text(const uint8_t *f, uint32_t n, char *out, uint32_t max)
{
    uint32_t o = 0, p, e = ax_info(f, n), info;
    char t[12];
    if (!e || max < 40u) return 0;
    o += ax_addr(f + 7, out + o);
    out[o++] = '>';
    o += ax_addr(f, out + o);
    for (p = 14; p + 2u < e; p += 7u) {            /* the digipeaters */
        uint32_t k = ax_addr(f + p, t);
        out[o++] = ',';
        for (uint32_t i = 0; i < k; i++) out[o++] = t[i];
        if (f[p + 6u] & 0x80u) out[o++] = '*';
    }
    out[o++] = ':';
    info = o;
    for (p = e; p < n && o + 1u < max; p++)
        out[o++] = (f[p] >= 32u && f[p] < 127u) ? (char)f[p] : '.';
    out[o] = 0;
    return info;
}
/* A message for us? info is ":ADDRESSEE :text" (len bytes of it), call is up to 6 characters.
   1: for this call and SSID; 2: for this call with another SSID (a sender that aimed at the wrong one, or a
   radio set to another SSID than its owner thinks); 0: not for us. Upper or lower case, the name padded to 9
   or not, and "-0" for no SSID all count. */
static uint32_t ax_to_me(const char *info, uint32_t len, const char *call, uint32_t ssid)
{
    uint32_t i = 1, s = 0, k = 0;
    if (len < 3u || info[0] != ':') return 0;
    for (; k < 6u && call[k] && call[k] != ' '; k++, i++)
        if (i >= len || ((info[i] ^ call[k]) & 0xDF)) return 0;   /* the name: letters in either case */
    if (!k) return 0;
    if (i < len && info[i] == '-')
        while (++i < len && info[i] >= '0' && info[i] <= '9') s = s * 10u + (uint32_t)(info[i] - '0');
    while (i < len && info[i] == ' ') i++;
    return i <= 10u && i < len && info[i] == ':' ? (s == ssid ? 1u : 2u) : 0;
}
/* The position in a position report: "!DDMM.mmN/DDDMM.mmW..." ('!' or '='), the same after a 7-character time ('/' or '@'),
   or inside an object (';', the position after the name and the time). Blanks for ambiguity count as 0. Compressed
   positions (a table character and eight base-91 characters) are read too. In units of 1/10000 minute (600000 to the
   degree, as the beacon uses), south and west negative. Items and the rest give 0 (Mic-E is ax_mice). No division: the core has none. */
static uint32_t ax_p0(const char *info)             /* where the position starts in the info, or 0 */
{
    return info[0] == '!' || info[0] == '=' ? 1u : info[0] == '/' || info[0] == '@' ? 8u : info[0] == ';' ? 18u : 0u;
}
static int32_t ax_ll(const char *s, uint32_t dd, uint32_t *bad)   /* "DDMM.mm" or "DDDMM.mm", no hemisphere */
{
    uint32_t v = 0, w = 0, i;
    for (i = 0; i < dd + 5u; i++) {
        uint32_t d = s[i] == ' ' ? 0u : (uint32_t)(s[i] - '0');
        if (i == dd + 2u) { *bad |= s[i] != '.'; continue; }
        *bad |= d > 9u;
        if (i < dd) w = w * 10u + d;               /* degrees */
        else v = v * 10u + d;                      /* MMmm: minutes and hundredths, 1/100 minute */
    }
    return (int32_t)(w * 600000u + v * 100u);
}
static int32_t ax_b91(const char *s, uint32_t div, uint32_t mul, uint32_t *bad)   /* four base-91 characters, divided by div (degrees) */
{
    uint32_t v = 0, q = 0, k;
    for (k = 0; k < 4u; k++) {
        uint32_t d = (uint32_t)(s[k] - 33);
        *bad |= d > 90u;
        v = v * 91u + d;
    }
    for (k = 9; k--;)                              /* v / div by subtraction: whole degrees in q, the rest in v */
        if (v >= (div << k)) { v -= div << k; q += 1u << k; }
    /* the rest is a fraction of div: times 600000 / div (1.575098 for latitude, twice that for longitude), as shifts */
    return (int32_t)(q * 600000u + mul * (v + (v >> 1) + (v >> 4) + (v >> 7) + (v >> 8) + (v >> 10)));
}
static uint32_t ax_pos(const char *info, uint32_t len, int32_t *lat, int32_t *lon)
{
    uint32_t p = ax_p0(info), bad = 0;
    if (!p || len < p + 13u) return 0;
    if (info[p] < '0' || info[p] > '9') {          /* compressed: table, 4 + 4 characters, symbol, 2 + 1 */
        *lat = 54000000 - ax_b91(info + p + 1u, 380926u, 1u, &bad);
        *lon = ax_b91(info + p + 5u, 190463u, 2u, &bad) - 108000000;
        return !bad;
    }
    if (len < p + 18u) return 0;
    *lat = ax_ll(info + p, 2, &bad);
    *lon = ax_ll(info + p + 9u, 3, &bad);
    bad |= (info[p + 7u] != 'N' && info[p + 7u] != 'S') || (info[p + 17u] != 'E' && info[p + 17u] != 'W');
    if (info[p + 7u] == 'S') *lat = -*lat;
    if (info[p + 17u] == 'W') *lon = -*lon;
    return !bad;
}
/* Mic-E: the latitude is in the six characters of the destination (digits, with the flags, in the case of the last three:
   P-Z = north, +100 degrees of longitude, west), the longitude in the first three bytes of the info (after the
   ` or '), each 28 more than its value. Same units as ax_pos. Speed, course and the message code are not read. */
static uint32_t ax_mice(const char *dst, const char *info, uint32_t len, int32_t *lat, int32_t *lon)
{
    uint32_t v[6], i, d, m;
    if (len < 9u || (info[0] != '`' && info[0] != '\'')) return 0;
    for (i = 0; i < 6u; i++) {
        char c = dst[i];
        v[i] = c >= '0' && c <= '9' ? (uint32_t)(c - '0') : c >= 'P' && c <= 'Y' ? (uint32_t)(c - 'P') : c >= 'A' && c <= 'J' ? (uint32_t)(c - 'A') : c == 'K' || c == 'L' || c == 'Z' ? 0u : 99u;
        if (v[i] > 9u) return 0;
    }
    *lat = (int32_t)((v[0] * 10u + v[1]) * 600000u + (v[2] * 10u + v[3]) * 10000u + (v[4] * 10u + v[5]) * 100u);
    if (dst[3] < 'P' || dst[3] > 'Z') *lat = -*lat;           /* 0-9, A-L: south; P-Z: north */
    d = (uint32_t)(uint8_t)info[1] - 28u;
    if (dst[4] >= 'P' && dst[4] <= 'Z') d += 100u;
    d = d >= 190u ? d - 190u : d >= 180u ? d - 80u : d;
    m = (uint32_t)(uint8_t)info[2] - 28u;
    if (m >= 60u) m -= 60u;
    if (d > 179u || m > 59u) return 0;
    *lon = (int32_t)(d * 600000u + m * 10000u + ((uint32_t)(uint8_t)info[3] - 28u) * 100u);
    if (dst[5] >= 'P' && dst[5] <= 'Z') *lon = -*lon;         /* P-Z: west, else east */
    return 1;
}
/* A position from any packet that has one: dst is the destination call (after the '>') for a Mic-E packet. */
static uint32_t ax_where(const char *dst, const char *info, uint32_t len, int32_t *lat, int32_t *lon)
{
    return info[0] == '`' || info[0] == '\'' ? ax_mice(dst, info, len, lat, lon) : ax_pos(info, len, lat, lon);
}
/* The way from the first place to the second: 1..8 for N NE E SE S SW W NW, 0 for the same place. Positions as ax_pos.
   East-west distances are shortened by the cosine of the latitude in three steps (0-40, 40-62, 62+ degrees); the
   diagonals begin at tan 22.5 = 5/12. Not worked out across the date line. *dist (if given) gets the distance in
   1/10000 minute (5400 to the km), as the larger leg plus 3/8 of the smaller: within 7 %. */
static uint32_t ax_dirx(int32_t la0, int32_t lo0, int32_t la1, int32_t lo1, uint32_t *dist)
{
    int32_t dy = la1 - la0, dx = lo1 - lo0;
    uint32_t a = (uint32_t)(la0 < 0 ? -la0 : la0), c = a < 24000000u ? 14u : a < 37200000u ? 9u : 5u;
    uint32_t x = ((uint32_t)(dx < 0 ? -dx : dx) >> 4) * c, y = (uint32_t)(dy < 0 ? -dy : dy);
    if (dist) *dist = x > y ? x + (y >> 1) - (y >> 3) : y + (x >> 1) - (x >> 3);
    if (!x && !y) return 0;
    if (y * 12u < x * 5u) return dx > 0 ? 3u : 7u;
    if (x * 12u < y * 5u) return dy > 0 ? 1u : 5u;
    return dy > 0 ? (dx > 0 ? 2u : 8u) : (dx > 0 ? 4u : 6u);
}
#define ax_dir(a, b, c, d) ax_dirx(a, b, c, d, 0)
#endif
