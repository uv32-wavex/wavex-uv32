/* The APRS heard list and message alert of src/aprs_rx_app.h on a computer: the real code, with the radio and the
   screen stubbed. Frames are put through the deframer as the radio's bits would be (as tests/test_aprs_rx.c does).
   Run: cc -Wall -Wextra -Werror -Wno-unused-function -o /tmp/t tests/test_aprs_list.c && /tmp/t */
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#define WX_APRSRX 1
#include "../src/aprs_rx.h"
/* ---- what main.c provides ------------------------------------------------------------------------------ */
enum { K_BACK = 1, K_OK, K_UP, K_DOWN, K_STAR, K_HASH, K_P1, K_P2 };
enum { SCR_APRS = 1 };
enum { M_VFO = 1 };
#define WIDTH 240u
#define C_BG 0
#define C_TEXT 1
#define C_DIM 2
#define C_ACCENT 3
#define C_GREEN 4
#define C_ORNG 5
#define C_CYAN 6
#define C_SEG 7
#define C_SELR 8
#define C_YEL 9
#define C_GROUP 10
typedef struct { int dummy; } Font;
static Font F_S8;
static uint32_t freq, mode, ap_fi, ap_call, ap_ssid, up_s, txing, ptt, is_open, in_menu = SCR_APRS, ap_edit, t_tapkey, t_tapleft;
static const uint32_t ap_fq[7] = { 14439000u };
#define AP_F (ap_fq[0])
static uint8_t digit_of[20];                       /* 0xFF: no key is a digit here */
static const char t_taps[10][9] = { " 0", ".,?!-/1@", "ABC2", "DEF3", "GHI4", "JKL5", "MNO6", "PQRS7", "TUV8", "WXYZ9" };
static char ln[32];
static unsigned big_text;
static unsigned notes, draws, last_title_unread, yellow_bar, squares; static uint32_t sq_col;
static unsigned last_fg[40];
static char shown[40][40]; static unsigned nshown;
static uint32_t udiv(uint32_t n, uint32_t d, uint32_t *r) { *r = n % d; return n / d; }
static uint32_t ck_ok = 1, ck_t;                   /* the clock of main.c: half milliseconds, counting while the loop runs */
static uint32_t w59, n59, n_arm, n02;
static void rf_write(uint32_t r, uint32_t v) { if (r == 0x59) { w59 = v; n59++; if (v == 0xC008u) n_arm++; } if (r == 0x02) n02++; }   /* n_arm: times the modem was set up (its FIFOs cleared) */
static const uint8_t *fq; static unsigned fq_n, fq_i, fq_sync;      /* the chip's FIFO: bits waiting to be read */
static uint32_t rf_read(uint32_t r)
{
    if (r == 0x0C) return fq_i < fq_n;
    if (r == 0x02) { uint32_t v = fq_i < fq_n ? 0x1000u : 0; if (fq_sync) { v |= 2u; fq_sync = 0; } return v; }
    if (r == 0x5F) { uint32_t w = 0; for (unsigned b = 0; b < 16; b++, fq_i++) { unsigned bit = fq_i < fq_n ? fq[fq_i] : 1u; w |= (bit << (7u - (b & 7u))) << (b & 8u); } return w; }   /* MSB first, low byte first */
    return 0;
}
static void rf_tune(void) {}
static uint32_t scanning, dual, dw_phase, dw_cnt, dw_hit, dw_hold;   /* what listen() uses to scan and to look at the other side */
static void t_bg_stop(void) {}
static void boot_note(uint32_t hz, uint32_t ms) { (void)hz; (void)ms; notes++; }
static void tool_bar(const char *t) { last_title_unread = !strcmp(t, "MESSAGE FOR YOU") || !strcmp(t, "FILTER: NEW MSG"); nshown = 0; yellow_bar = 0; squares = 0; draws++; strncpy(shown[nshown], t, 39); shown[nshown++][39] = 0; }
static void text(const Font *f, uint32_t x, uint32_t y, const char *s, uint32_t fg, uint32_t bg)
{ (void)f; (void)x; (void)y; (void)bg; if (nshown < 40) { last_fg[nshown] = fg; strncpy(shown[nshown], s, 39); shown[nshown++][39] = 0; } }
static void text_c(const Font *f, uint32_t y, const char *s, uint32_t fg, uint32_t bg) { (void)f; (void)y; (void)fg; (void)bg; if (nshown < 40) { strncpy(shown[nshown], s, 39); shown[nshown++][39] = 0; } }
static Font F_MED;
static void freq_line(uint32_t f, uint32_t y, uint32_t c) { (void)f; (void)y; (void)c; }
static void hint(uint32_t x, uint32_t y, const char *s) { (void)x; (void)y; if (nshown < 40) { strncpy(shown[nshown], s, 39); shown[nshown++][39] = 0; } }
static void lcd_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t c) { (void)x; if (y == 0 && h == 28 && c == C_YEL) yellow_bar = 1; if (w == 6 && h == 6) { squares++; sq_col = c; } }
static void ln_clear(uint32_t n) { for (uint32_t i = 0; i < sizeof ln; i++) ln[i] = i < n ? ' ' : 0; }
static void ln_str(uint32_t at, const char *s) { while (*s && at < sizeof ln - 1) ln[at++] = *s++; }
static void ln_num(uint32_t at, uint32_t v, uint32_t n, char pad)
{ for (uint32_t i = n; i--;) { ln[at + i] = (char)('0' + v % 10); v /= 10; if (!v && i) { while (i--) ln[at + i] = pad; break; } } }
static void ap_draw(void) {}
static uint32_t slen(const char *s) { return (uint32_t)strlen(s); }
static const char *pk(const char *l, uint32_t n) { while (n--) l += strlen(l) + 1; return l; }
static int32_t ap_lat, ap_lon; static uint32_t have_pos;
static uint32_t ap_pos(void) { return have_pos; }
static void ap_unpack(char *o) { memcpy(o, "N0CALL", 7); }
static uint32_t ap_hdr(uint8_t *f) { (void)f; return 0; }
static uint32_t ap_fcs(uint8_t *f, uint32_t n) { (void)f; return n; }
static unsigned ntx, txlen; static uint8_t txf[200];
static uint32_t ap_tx(const uint8_t *f, uint32_t n) { ntx++; txlen = n; memcpy(txf, f, n < 200 ? n : 200); return 1; }
static _Alignas(8) unsigned char host_mem[2048];
#define APRX_PTR ((ApRxState *)host_mem)
#include "../src/aprs_rx_app.h"
/* ---- sender side, as in test_aprs_rx.c ------------------------------------------------------------------ */
static uint8_t bits[40000]; static unsigned nb, tone, ones;
static void bit_(unsigned b) { bits[nb++] = (uint8_t)b; }
static void nrzi(unsigned b) { if (!b) tone ^= 1; bit_(tone); }
static void byte_(unsigned c, unsigned stuff)
{ for (unsigned i = 0; i < 8; i++) { unsigned b = (c >> i) & 1; nrzi(b); if (stuff) { if (b) { if (++ones == 5) { nrzi(0); ones = 0; } } else ones = 0; } else ones = 0; } }
static unsigned crc16(const uint8_t *p, unsigned n)
{ unsigned c = 0xFFFF; for (unsigned i = 0; i < n; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = (c & 1) ? (c >> 1) ^ 0x8408 : c >> 1; } return c ^ 0xFFFF; }
static void addr(uint8_t *f, unsigned *n, const char *c, unsigned ssid, unsigned last)
{ for (int i = 0; i < 6; i++) f[(*n)++] = (uint8_t)((c[i] ? c[i] : ' ') << 1); f[(*n)++] = (uint8_t)(0x60 | (ssid << 1) | last); }
static void heard(const char *src, unsigned ssid, const char *info)   /* one frame, through the deframer into the list */
{
    uint8_t f[300]; unsigned n = 0; char pad[7] = "      ";
    nb = tone = ones = 0;
    memcpy(pad, src, strlen(src));
    addr(f, &n, "APRS", 0, 0); addr(f, &n, pad, ssid, 1); f[n++] = 3; f[n++] = 0xF0;
    for (const char *c = info; *c; c++) f[n++] = (uint8_t)*c;
    unsigned x = crc16(f, n); f[n++] = (uint8_t)x; f[n++] = (uint8_t)(x >> 8);
    for (int i = 0; i < 12; i++) byte_(0x7E, 0);
    for (unsigned i = 0; i < n; i++) byte_(f[i], 1);
    for (int i = 0; i < 3; i++) byte_(0x7E, 0);
    for (unsigned i = 0; i < nb; i++) { ax_bit(&aprx.rx, bits[i]); if (aprx.rx.ready) ap_rx_take(); }
}
static unsigned fg_of(const char *s) { for (unsigned i = 0; i < nshown; i++) if (strstr(shown[i], s)) return last_fg[i]; return 999; }
static unsigned has(const char *s) { for (unsigned i = 0; i < nshown; i++) if (strstr(shown[i], s)) return 1; return 0; }
int main(void)
{
    memset(digit_of, 0xFF, sizeof digit_of);
    ap_call = 1; ap_ssid = 7; aprx.on = 1; aprx.view = APV_HEARD;
    /* a message for N0CALL-7 followed by ten unrelated beacons: it stays */
    heard("K1ABC", 3, ":N0CALL-7 :hello there{1");
    assert(aprx.n == 1 && (aprx.h[0].ef & APF_ME) && (aprx.h[0].ef & APF_NEW) && notes == 1 && aprx.sel == 0);
    for (int i = 0; i < 10; i++) { char b[40]; snprintf(b, sizeof b, "!4903.50N/07201.75W-b%d", i); heard("W1XYZ", (unsigned)i & 7u, b); }
    assert(aprx.n == AP_HN);
    unsigned mine = 0, at = 0;
    for (unsigned i = 0; i < aprx.n; i++) if (aprx.h[i].ef & APF_ME) { mine++; at = i; }
    assert(mine == 1 && !strncmp(aprx.h[at].t, "K1ABC-3>", 8));
    assert(aprx.sel == at);                         /* the list stays on the unread message, not the newest beacon */
    /* drawn: the title says so, the text is shown without the addressee part */
    ap_rx_draw(); assert(last_title_unread && has("hello there{1") && has("K1ABC-3>APRS"));
    /* reading it: any key with it on screen */
    assert(ap_rx_key(K_OK)); assert(!(aprx.h[aprx.sel].ef & APF_NEW)); assert(aprx.view == APV_PACKET && !aprx.rev); aprx.view = APV_HEARD;   /* OK opens the packet, it no longer turns the bit order */
    ap_rx_draw(); assert(!last_title_unread);
    /* it still stays when the list is full of other traffic (it is read, but still mine) */
    for (int i = 0; i < 20; i++) heard("W2ABC", 0, ">status");
    mine = 0; for (unsigned i = 0; i < aprx.n; i++) mine += (aprx.h[i].ef & APF_ME) != 0;
    assert(mine == 1);
    /* other SSID, lower case, no padding: flagged too, as "your call" */
    notes = 0; heard("K1ABC", 0, ":n0call-9:ping"); assert((aprx.h[0].ef & APF_NEAR) && !(aprx.h[0].ef & APF_ME) && notes == 1);
    heard("K1ABC", 0, ":N0CALL   :ping0{3"); assert(aprx.h[0].ef & APF_NEAR);
    heard("K1ABC", 0, ":N0CALL-0 :ping0{3"); assert(aprx.h[0].ef & APF_NEAR);
    /* a long path is no problem: matching is done on the frame, not the shortened text */
    heard("K1ABC", 0, ":N0CALL-7 :this text is much longer than a hundred characters minus the header because it goes on and on and on{9");
    assert(aprx.h[0].ef & APF_ME);
    /* list full of my messages: the oldest of them goes, never the newest */
    for (int i = 0; i < 9; i++) { char b[40]; snprintf(b, sizeof b, ":N0CALL-7 :m%d", i); heard("K1ABC", 0, b); }
    assert(aprx.n == AP_HN && strstr(aprx.h[0].t, "m8") && strstr(aprx.h[1].t, "m7") && strstr(aprx.h[AP_HN - 1u].t, "m3"));
    /* a frame that is not a UI frame changes nothing: build one with control 0x13 */
    { unsigned before = aprx.n; char first[AP_HL]; memcpy(first, aprx.h[0].t, AP_HL);
      uint8_t f[40]; unsigned n = 0; nb = tone = ones = 0;
      addr(f, &n, "APRS", 0, 0); addr(f, &n, "K1ABC ", 0, 1); f[n++] = 0x13; f[n++] = 0xF0; f[n++] = 'x'; f[n++] = 'y'; f[n++] = 'z'; f[n++] = 'z'; f[n++] = 'z';
      unsigned x = crc16(f, n); f[n++] = (uint8_t)x; f[n++] = (uint8_t)(x >> 8);
      for (int i = 0; i < 12; i++) byte_(0x7E, 0);
      for (unsigned i = 0; i < n; i++) byte_(f[i], 1);
      for (int i = 0; i < 3; i++) byte_(0x7E, 0);
      for (unsigned i = 0; i < nb; i++) { ax_bit(&aprx.rx, bits[i]); if (aprx.rx.ready) ap_rx_take(); }
      assert(aprx.n == before && !memcmp(first, aprx.h[0].t, AP_HL) && 1); }
    /* no call sign set: nothing is flagged, and the empty list says so */
    ap_call = 0; heard("K1ABC", 0, ":N0CALL-7 :hi"); assert(!(aprx.h[0].ef & APF_FOR));
    /* reminders: while unread, every AP_NAG seconds, four times at most; and the view jumps to the list */
    ap_call = 1; aprx.view = APV_BEACON; aprx.sel = 0; memset(aprx.h, 0, sizeof aprx.h); aprx.n = 0; notes = 0; up_s = 1000;
    heard("K1ABC", 0, ":N0CALL-7 :wake up"); assert(aprx.view == APV_HEARD && notes == 1);
    for (up_s = 1000; up_s < 1200; up_s++) ap_rx_poll();
    assert(notes == 1 + 4);
    /* typing a call sign: the key goes to the call sign entry, not to the list */
    aprx.view = APV_BEACON; ap_edit = 1; assert(!ap_rx_key(K_OK)); ap_edit = 0;
    /* the poll path: a frame through the FIFO is counted under the polarity in use */
    { uint8_t f[80]; unsigned n = 0, x;
      memset(&aprx.sy, 0, sizeof aprx.sy); memset(&aprx.okp, 0, sizeof aprx.okp); aprx.pol = 1; aprx.cur = 1; aprx.hold = 0; aprx.rev = 0;
      nb = tone = ones = 0;
      addr(f, &n, "APRS", 0, 0); addr(f, &n, "K1ABC ", 0, 1); f[n++] = 3; f[n++] = 0xF0; for (const char *c = ">via fifo"; *c; c++) f[n++] = (uint8_t)*c;
      x = crc16(f, n); f[n++] = (uint8_t)x; f[n++] = (uint8_t)(x >> 8);
      for (int i = 0; i < 12; i++) byte_(0x7E, 0);
      for (unsigned i = 0; i < n; i++) byte_(f[i], 1);
      for (int i = 0; i < 4; i++) byte_(0x7E, 0);
      fq = bits; fq_n = nb; fq_i = 0; fq_sync = 1; up_s = 7000;
      for (int i = 0; i < 40 && fq_i < fq_n; i++) ap_rx_poll();
      assert(aprx.sy[1] == 1 && aprx.sy[0] == 0 && aprx.okp[1] == 1 && aprx.okp[0] == 0 && strstr(aprx.h[0].t, ">via fifo"));
      aprx.cur = 0; aprx.pol = 0; nb = tone = ones = 0;                       /* the same on the other polarity */
      for (int i = 0; i < 12; i++) byte_(0x7E, 0);
      for (unsigned i = 0; i < n; i++) byte_(f[i], 1);
      for (int i = 0; i < 4; i++) byte_(0x7E, 0);
      fq_n = nb; fq_i = 0; fq_sync = 1;
      for (int i = 0; i < 40 && fq_i < fq_n; i++) ap_rx_poll();
      assert(aprx.sy[0] == 1 && aprx.okp[0] == 1 && aprx.okp[1] == 1);
      fq_n = fq_i = 0; }
    /* watching stations: P1 marks the station of the packet picked (+), key 1 shows only those (and messages for me) */
    digit_of[10] = 1; digit_of[12] = 3;                                  /* key number 10 is the 1 key, 12 the 3 key in this test */
    ap_call = 1; ap_ssid = 7; aprx.view = APV_HEARD; aprx.on = 1; memset(aprx.h, 0, sizeof aprx.h); aprx.n = 0; aprx.nw = 0; aprx.fil = 0; aprx.sel = 0;
    heard("AA1AA", 1, ">one"); heard("BB2BB", 0, ">two"); heard("CC3CC", 2, ">three"); heard("BB2BB", 0, ">two again");
    assert(aprx.n == 4); aprx.sel = 3; assert(!strncmp(aprx.h[3].t, "AA1AA-1", 7));
    assert(ap_rx_key(K_P1) && aprx.nw == 1 && (aprx.h[3].ef & APF_WATCH) && aprx.n == 4);   /* marked, nothing hidden yet */
    aprx.sel = 1; assert(!strncmp(aprx.h[1].t, "CC3CC-2", 7)); assert(ap_rx_key(K_P1) && aprx.nw == 1 && (aprx.h[1].ef & APF_WATCH) && !(aprx.h[3].ef & APF_WATCH));   /* another station replaces the first: only one is watched */
    for (int i = 0; i < 12; i++) heard("ZZ9ZZ", 0, ">noise");                                  /* heavy traffic: watched ones are not pushed out */
    { unsigned w = 0; for (unsigned i = 0; i < aprx.n; i++) w += (aprx.h[i].ef & APF_WATCH) != 0; assert(w == 1); }
    aprx.sel = 0; assert(ap_rx_key(10) && aprx.fil && aprx.n == 1);                           /* the filter: only the one */
    heard("ZZ9ZZ", 0, ">hidden"); heard("CC3CC", 2, ">again"); assert(aprx.n == 2 && strstr(aprx.h[0].t, ">again"));
    heard("DD4DD", 0, ":N0CALL-7 :for me"); assert(aprx.n == 3 && (aprx.h[0].ef & APF_ME));    /* a message for me always gets through */
    ap_rx_draw(); assert(!yellow_bar && has("1:filter") && fg_of("1:filter") == C_YEL);   /* the filter is on: "1:filter" is yellow */
    aprx.sel = 1; assert(!strncmp(aprx.h[1].t, "CC3CC-2", 7)); assert(ap_rx_key(K_P1) && aprx.nw == 0);   /* stop watching CC3CC */
    assert(aprx.n == 1);                                                                      /* its packets leave the filtered list */
    assert(ap_rx_key(10) && !aprx.fil);                                                       /* filter off again */
    ap_rx_draw(); assert(!yellow_bar && fg_of("1:filter") != C_YEL);                                      /* ... and it is not yellow */
    aprx.sel = 0; for (unsigned i = 0; i < aprx.n; i++) aprx.h[i].ef &= (uint8_t)~APF_NEW;   /* nothing unread: the plain title */
    assert(ap_rx_key(10) && aprx.fil); ap_rx_draw(); assert(has("APRS HEARD") && has("1:filter") && fg_of("1:filter") == C_YEL && !last_title_unread);
    assert(ap_rx_key(10) && !aprx.fil); ap_rx_draw(); assert(has("APRS HEARD") && has("1:filter") && fg_of("1:filter") != C_YEL);
    heard("QQ7QQ", 0, ">visible"); assert(strstr(aprx.h[0].t, ">visible"));
    for (int i = 0; i < 4; i++) { char nm[7]; snprintf(nm, sizeof nm, "S%dS%dS", i, i); heard(nm, 0, ">x"); aprx.sel = 0; ap_rx_key(K_P1); assert(aprx.nw == 1); }
    assert(aprx.nw == AP_NW && ap_wfind("S3S3S>x") == 0 && ap_wfind("S2S2S>x") == 1);   /* each one replaces the one before */
    aprx.nw = 0; aprx.fil = 0;
    /* colours: for my SSID yellow, my call with another SSID orange, others as before */
    memset(aprx.h, 0, sizeof aprx.h); aprx.n = 0; aprx.sel = 0; aprx.view = APV_HEARD;
    heard("K1ABC", 0, ":N0CALL-7 :to my ssid"); heard("K2ABC", 0, ":N0CALL-9 :to my call"); heard("K3ABC", 0, ">plain");
    aprx.h[0].ef = aprx.h[1].ef = aprx.h[2].ef = 0; aprx.h[2].ef = APF_ME; aprx.h[1].ef = APF_NEAR; aprx.sel = 0;
    ap_rx_draw(); assert(fg_of("K3ABC") != C_YEL);
    aprx.sel = 2; ap_rx_draw(); assert(fg_of("K1ABC>APRS") == C_YEL);
    aprx.sel = 1; ap_rx_draw(); assert(fg_of("K2ABC>APRS") == C_ORNG);
    /* which way: a position report puts N NE E SE S SW W NW at the right edge of its row; nothing without a position or a fix */
    { const char *row = 0; int32_t d = 600000;
      memset(aprx.h, 0, sizeof aprx.h); aprx.n = 0; aprx.nw = 0; aprx.fil = 0; aprx.view = APV_HEARD; ap_lat = 45 * d; ap_lon = -72 * d; have_pos = 1;
      heard("K9AAA", 0, "!4600.00N/07100.00W-x");                     /* a degree north, a degree east */
      heard("K9BBB", 0, "!4400.00N/07100.00W-x");                     /* a degree south, a degree east */
      heard("K9CCC", 0, "=4500.00N/07300.00W>x");                     /* due west */
      heard("K9DDD", 0, ">no position");
      heard("K9EEE", 0, "!/5L!!<*e7>{?");                             /* compressed: not worked out */
      assert(aprx.h[4].dir == 2 && aprx.h[3].dir == 4 && aprx.h[2].dir == 7 && aprx.h[1].dir == 0 && aprx.h[0].dir == 0);
      aprx.sel = 0; ap_rx_draw();
      for (unsigned i = 0; i < nshown; i++) if (!strncmp(shown[i] + 2, "K9AAA ", 6)) row = shown[i];
      assert(row && row[27] == 'N' && row[28] == 'E');
      row = 0; for (unsigned i = 0; i < nshown; i++) if (!strncmp(shown[i] + 2, "K9CCC ", 6)) row = shown[i];
      assert(row && row[27] == 'W' && row[28] == ' ');
      have_pos = 0; heard("K9FFF", 0, "!4600.00N/07100.00W-x"); assert(aprx.h[0].dir == 0);   /* no fix: no direction */
      have_pos = 1; }
    /* the packet view: OK opens it, Up / Down page, Back returns; mode bits is key 3 */
    { const char *s2; unsigned n0;
      memset(aprx.h, 0, sizeof aprx.h); aprx.n = 0; aprx.nw = 0; aprx.fil = 0; aprx.view = APV_HEARD; aprx.rev = 0; ap_lat = 45 * 600000; ap_lon = -72 * 600000; have_pos = 1;
      ntx = 0; assert(ap_rx_key(K_OK) == 1 && aprx.view == APV_HEARD && ntx == 0);                 /* nothing to open: nothing happens, and above all no beacon (the key is not passed on) */
      heard("W1AAA", 0, ":N0CALL-7 :see you at the park{3"); heard("K9AAA", 3, "!4600.00N/07100.00W>Bob on the road");
      aprx.sel = 0; assert(ap_rx_key(K_OK) && aprx.view == APV_PACKET);
      ap_rx_draw(); assert(has("APRS PACKET") && has("K9AAA-3") && has("Position") && has("4600.00N 07100.00W") && has("direct") && has("Bob on the road") && !has("4600.00N/07100") && squares == 0 && has("NE"));
      assert(has("NE") && (has("135 km") || has("134 km") || has("136 km") || has("133 km") || has("137 km") || has("132 km") || has("138 km")));
      assert(ap_rx_key(K_UP) && aprx.view == APV_PACKET);                                          /* other keys change nothing here */
      aprx.sel = 1; ap_rx_draw(); assert(has("W1AAA") && has("Message") && squares == 0);       /* a message with no position: no arrow */
      assert(ap_rx_key(K_BACK) && aprx.view == APV_HEARD);                                        /* Back: the list, not out of the app */
      n0 = n59; assert(ap_rx_key(12) && aprx.rev == 1 && n59 > n0); assert(ap_rx_key(12) && aprx.rev == 0);
      heard("OBJ1S", 0, ";LEADER   *092345z4600.00N/07100.00W>storm chasers"); aprx.sel = 0; aprx.view = APV_PACKET;
      ap_rx_draw(); assert(has("Object") && has("LEADER") && has("4600.00N 07100.00W") && has("storm chasers")); aprx.view = APV_HEARD;
      (void)s2; }
    /* sending a message: once, when the channel is free; no number, no wait for an ack, no second try */
    { aprx.view = APV_MSG; aprx.foc = 0; aprx.on = 1; ap_call = 1; ntx = 0; is_open = 0; up_s = 9000;
      memset(aprx.to, 0, sizeof aprx.to); memset(aprx.msg, 0, sizeof aprx.msg); strcpy(aprx.to, "K1ABC-7"); strcpy(aprx.msg, "HELLO");
      assert(ap_rx_key(K_OK) && aprx.mst == APM_SENDING && ntx == 0);
      ap_rx_poll(); assert(ntx == 1 && aprx.mst == APM_SENT);
      for (up_s = 9001; up_s < 9200; up_s++) ap_rx_poll();
      assert(ntx == 1 && aprx.mst == APM_SENT);                                               /* never again, whatever comes back */
      { unsigned braces = 0; for (unsigned i = 0; i < txlen; i++) braces += txf[i] == '{'; assert(braces == 0); }   /* no message number: nobody is asked to ack */
      assert(ap_rx_draw() == APV_MSG && has("Sent") && !has("No ack") && !has("Delivered") && !has("waiting for ack"));
      /* a busy channel: waits, but not for ever */
      is_open = 1; up_s = 9300; ntx = 0; aprx.mst = APM_IDLE; assert(ap_rx_key(K_OK) && aprx.mst == APM_SENDING);
      for (up_s = 9300; up_s < 9314; up_s++) ap_rx_poll();
      assert(ntx == 0 && aprx.mst == APM_SENDING);
      for (up_s = 9314; up_s < 9320; up_s++) ap_rx_poll();
      assert(ntx == 1 && aprx.mst == APM_SENT);
      /* leaving before it went out: it does not go out later */
      is_open = 1; up_s = 9400; ntx = 0; aprx.mst = APM_IDLE; ap_rx_key(K_OK); ap_rx_close(); assert(aprx.mst == APM_IDLE);
      aprx.on = 1; in_menu = SCR_APRS; for (up_s = 9400; up_s < 9500; up_s++) ap_rx_poll(); assert(ntx == 0);
      is_open = 0; aprx.view = APV_HEARD; }
    /* auto polarity: turns every ~35 ms of the clock while idle (not every so many passes), holds while a frame is coming, fixed when chosen */
    aprx.pol = 2; aprx.cur = 0; aprx.hold = 0; aprx.rx.inframe = 0; aprx.act = 0; up_s = 5000; n59 = 0; ck_t = 100000u;
    for (int i = 0; i < 500; i++) { ck_t += 4u; ap_rx_poll(); }       /* a second of passes of 2 ms */
    assert(n59 >= 26 && n59 <= 29 && aprx.cur == (n59 & 1u) && ((w59 & 0x400u) != 0) == (aprx.cur != 0));
    { uint32_t t0 = ck_t, w0 = n59, at[3]; unsigned k = 0;               /* the time between turns, as the clock shows it */
      while (k < 3 && ck_t - t0 < 400u) { ck_t += 4u; ap_rx_poll(); if (n59 != w0) { w0 = n59; at[k++] = ck_t; } }
      assert(k == 3 && at[1] - at[0] >= 70u && at[1] - at[0] <= 74u && at[2] - at[1] >= 70u && at[2] - at[1] <= 74u); }
    for (int i = 0; i < 500; i++) { ck_t += 80u; n59 = 0; ap_rx_poll(); assert(n59 == 1); }   /* slow passes (40 ms): one turn each, never a burst */
    aprx.hold = up_s + 2u; n59 = 0;
    for (int i = 0; i < 500; i++) { ck_t += 4u; ap_rx_poll(); }
    assert(n59 == 0);                                /* a frame is coming: no turning under it */
    up_s += 2u; for (int i = 0; i < 20; i++) { ck_t += 4u; ap_rx_poll(); } assert(n59 >= 1);
    aprx.rx.inframe = 1; n59 = 0; for (int i = 0; i < 500; i++) { ck_t += 4u; ap_rx_poll(); } assert(n59 == 0); aprx.rx.inframe = 0;
    ck_ok = 0; n59 = 0; for (int i = 0; i < 500; i++) { ck_t += 4u; ap_rx_poll(); } assert(n59 <= 1); ck_ok = 1;   /* no clock: no fast turning (once a second at most) */
    for (int i = 0; i < 20; i++) { ck_t += 4u; ap_rx_poll(); }
    aprx.pol = 1; aprx.cur = 1; n59 = 0; for (int i = 0; i < 200; i++) ap_rx_poll(); assert(n59 == 0 && aprx.cur == 1);
    aprx.view = APV_HEARD; aprx.pol = 0; assert(ap_rx_key(K_HASH) && aprx.pol == 1 && aprx.cur == 1);
    assert(ap_rx_key(K_HASH) && aprx.pol == 2); assert(ap_rx_key(K_HASH) && aprx.pol == 0 && aprx.cur == 0);
    /* two frames in one transmission, one or two flags apart: both are heard, and the modem is set up once (3) */
    for (unsigned gap = 1; gap <= 2; gap++) {
      uint8_t f[80]; unsigned n, x; char tx[2][20] = { ">first of two", ">second of two" };
      memset(aprx.h, 0, sizeof aprx.h); aprx.n = 0; aprx.fil = 0; aprx.nw = 0; aprx.sel = 0; aprx.view = APV_HEARD;
      aprx.pol = 1; aprx.cur = 0; aprx.hold = 0; aprx.rev = 0; aprx.act = 0; ap_rx_arm(); n_arm = 0;
      nb = tone = ones = 0;
      for (int i = 0; i < 12; i++) byte_(0x7E, 0);
      for (unsigned k = 0; k < 2; k++) {
          n = 0; addr(f, &n, "APRS", 0, 0); addr(f, &n, "K1ABC ", 0, 1); f[n++] = 3; f[n++] = 0xF0; for (const char *c = tx[k]; *c; c++) f[n++] = (uint8_t)*c;
          x = crc16(f, n); f[n++] = (uint8_t)x; f[n++] = (uint8_t)(x >> 8);
          for (unsigned i = 0; i < n; i++) byte_(f[i], 1);
          for (unsigned i = 0; i < (k ? 3u : gap); i++) byte_(0x7E, 0);
      }
      for (int i = 0; i < 40; i++) bit_(tone);                              /* the carrier goes: the line is idle */
      fq = bits; fq_n = nb; fq_i = 0; fq_sync = 1; up_s = 8000;
      for (int i = 0; i < 40 && fq_i < fq_n; i++) ap_rx_poll();
      assert(aprx.n == 2 && strstr(aprx.h[0].t, ">second of two") && strstr(aprx.h[1].t, ">first of two"));
      assert(n_arm <= 1);                                                   /* only the end of the transmission sets the modem up again */
      fq_n = fq_i = 0;
    }
    /* a bad frame in front does not cost the good one behind it */
    { uint8_t f[80]; unsigned n = 0, x;
      memset(aprx.h, 0, sizeof aprx.h); aprx.n = 0; aprx.act = 0; ap_rx_arm(); n_arm = 0; aprx.rx.bad = 0;
      nb = tone = ones = 0;
      for (int i = 0; i < 12; i++) byte_(0x7E, 0);
      addr(f, &n, "APRS", 0, 0); addr(f, &n, "K1ABC ", 0, 1); f[n++] = 3; f[n++] = 0xF0; for (const char *c = ">broken one"; *c; c++) f[n++] = (uint8_t)*c;
      x = crc16(f, n) ^ 1u; f[n++] = (uint8_t)x; f[n++] = (uint8_t)(x >> 8);
      for (unsigned i = 0; i < n; i++) byte_(f[i], 1);
      byte_(0x7E, 0);
      n = 0; addr(f, &n, "APRS", 0, 0); addr(f, &n, "K1ABC ", 0, 1); f[n++] = 3; f[n++] = 0xF0; for (const char *c = ">good one"; *c; c++) f[n++] = (uint8_t)*c;
      x = crc16(f, n); f[n++] = (uint8_t)x; f[n++] = (uint8_t)(x >> 8);
      for (unsigned i = 0; i < n; i++) byte_(f[i], 1);
      for (int i = 0; i < 3; i++) byte_(0x7E, 0);
      for (int i = 0; i < 40; i++) bit_(tone);
      fq = bits; fq_n = nb; fq_i = 0; fq_sync = 1;
      for (int i = 0; i < 40 && fq_i < fq_n; i++) ap_rx_poll();
      assert(aprx.rx.bad == 1 && aprx.n == 1 && strstr(aprx.h[0].t, ">good one") && n_arm <= 1);
      fq_n = fq_i = 0; }
    /* the transmission is over (idle line, or a sync that led nowhere): the modem is set up again, and not before */
    { aprx.act = 0; ap_rx_arm(); n_arm = 0; nb = tone = ones = 0;
      for (int i = 0; i < 8; i++) byte_(0x7E, 0);
      fq = bits; fq_n = nb; fq_i = 0; fq_sync = 1; up_s = 8100;
      for (int i = 0; i < 10 && fq_i < fq_n; i++) ap_rx_poll();
      assert(n_arm == 0 && aprx.act);                                       /* flags only: still listening to this transmission */
      fq_n = fq_i = 0; for (up_s = 8100; up_s < 8110; up_s++) ap_rx_poll();
      assert(n_arm == 1 && !aprx.act); }                                    /* nothing for 3 s: set up again */
    /* a stall of the main loop: several FIFO-fulls are waiting at once, and one pass reads them all (5) */
    { uint8_t f[120]; unsigned n = 0, x, polls = 0;
      memset(aprx.h, 0, sizeof aprx.h); aprx.n = 0; aprx.act = 0; ap_rx_arm(); n_arm = 0;
      nb = tone = ones = 0;
      for (int i = 0; i < 12; i++) byte_(0x7E, 0);
      addr(f, &n, "APRS", 0, 0); addr(f, &n, "K1ABC ", 0, 1); f[n++] = 3; f[n++] = 0xF0;
      for (const char *c = ">a long beacon text to fill a good part of the fifo, as after a stall of the main loop"; *c; c++) f[n++] = (uint8_t)*c;
      x = crc16(f, n); f[n++] = (uint8_t)x; f[n++] = (uint8_t)(x >> 8);
      for (unsigned i = 0; i < n; i++) byte_(f[i], 1);
      for (int i = 0; i < 3; i++) byte_(0x7E, 0);
      for (int i = 0; i < 40; i++) bit_(tone);
      assert(nb > 8 * 64);                                                  /* more than eight FIFO-fulls (4 words of 16 bits) */
      fq = bits; fq_n = nb; fq_i = 0; fq_sync = 1;
      while (fq_i < fq_n && !aprx.n && polls < 40) { ap_rx_poll(); polls++; }
      assert(aprx.n == 1 && strstr(aprx.h[0].t, ">a long beacon") && polls <= 3);   /* it took (nb / 64) polls, 4 words each, before */
      fq_n = fq_i = 0; }
    /* nothing else may retune the radio while the app is open: the hook main.c's listen() asks, a scan and a look at the
       other side stopped on opening, dual watch left as the user set it */
    aprx.on = 0; assert(!ap_rx_busy());
    freq = 14550000u; mode = 2; scanning = 1; dual = 1; dw_phase = 1; dw_cnt = 4; dw_hit = 1; dw_hold = 7;
    ap_rx_open();
    assert(ap_rx_busy() && aprx.on && freq == AP_F && mode == M_VFO);
    assert(!scanning && !dw_phase && !dw_cnt && !dw_hit && !dw_hold);   /* the look ended, the scan stopped */
    assert(dual == 1);
    ap_rx_close();
    assert(!ap_rx_busy() && freq == 14550000u && mode == 2 && dual == 1);   /* radio back as it was, dual watch still the user's */
    ap_rx_close(); assert(!ap_rx_busy());            /* closing twice does nothing */
    puts("ok");
    return 0;
}
