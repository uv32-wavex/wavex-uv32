#if WX_APRSRX
/* APRS receive and text messages (WX_APRSRX=1 builds only, experimental): the "heard" views of the APRS app.
   Included by src/main.c right after ap_tx(), so it can use the APRS app's own pieces (ap_hdr, ap_fcs, ap_tx,
   AP_F, ap_call, ap_edit) and the app can call the ap_rx_* entry points below. The app has these hooks and no more:
     ap_rx_open()    the APRS app opens              ap_rx_close()   the app is left (tool_close)
     ap_rx_draw()    1 = a heard view drew itself    ap_rx_key(k)    1 = the key was used here
     ap_rx_poll()    every main-loop pass            ap_rx_resume()  after any transmission (the modem is set up again)
     ap_rx_busy()    1 = the app holds the receiver: listen() makes no dual watch look while it does
   The radio chip has no Bell 202 mode. Its data modem is set to 1200 bit/s FFSK, with the on-air flag pattern
   (NRZI'd 0x7E, 1111 1110) as the sync word, and hands the bits over through its FIFO, as the POCSAG pager does.
   src/aprs_rx.h (tested on a computer by tests/test_aprs_rx.c) undoes NRZI, stuffing and the X.25 check.
   Which FFSK mode hears 1200 / 2200 Hz is settled on the radio: * mode, # polarity, OK bit order.
   The state lives at 0x20003800, the spare RAM the pager uses, so the two cannot be built together. */
#include "aprs_rx.h"

#define AP_HN 6u                                   /* packets kept, newest first */
#define AP_HL 100u                                 /* characters kept of each */
#define AP_ROW 29u                                 /* characters in a line of the small font */
#define AP_NW 1u                                   /* stations that can be watched: one */
#define AP_NAG 15u                                 /* seconds between reminders of a message not yet read */
enum { APV_BEACON, APV_HEARD, APV_MSG, APV_PACKET };           /* what the APRS app shows */
enum { APF_ME = 1, APF_NEAR = 2, APF_NEW = 4, APF_FOR = 3, APF_WATCH = 8, APF_KEEP = 11 };   /* per packet: for my call and SSID; for my call, another SSID; not read yet; from a station watched. KEEP: never pushed out */
enum { APM_IDLE, APM_SENDING, APM_SENT, APM_NOSEND, APM_NOCALL };   /* the last message */

typedef struct {
    char t[AP_HL];                                 /* "SRC>DST,PATH*:info" */
    uint8_t ef, ie, dir;                           /* APF_* flags; where the info starts in the text; the way to it (ax_dir, 0 unknown) */
} ApHeard;
typedef struct {                                   /* the small fields first: the core reaches a byte only 31 from the base in one instruction */
    uint8_t n, sel, nw, fil, nagn, view, dm, pol, cur, rev, on, rearm, dirty, fi;   /* nw: stations watched; fil: show only them (and messages for me); pol: 0 normal 1 inverted 2 auto; cur: the one in use; pt: when it may be turned next; hold: no turning until up_s reaches it; fi: region tuned */
    uint8_t foc, mst, act;                         /* field in use; APM_*; act: a sync was heard and its transmission is being read */
    char w[AP_NW][10];                             /* the stations watched (P1) */
    uint16_t sy[2], okp[2];                        /* sync words and good frames, by polarity in use (normal, inverted) */
    uint32_t save_f, save_m, syncs, mdue, msec, nag, hold;   /* radio put back on leaving; sync words seen; next send; last second looked at; last reminder */
    uint32_t ts, pt;                               /* up_s when a sync or data last came; clock half-ms of the next polarity turn */
    uint16_t saved[10];                            /* the chip's registers as the app found them */
    char to[10], msg[59];                          /* the message being written / sent */
    AxRx rx;
    ApHeard h[AP_HN];                              /* newest first */
} ApRxState;
_Static_assert(sizeof(ApRxState) <= 2048, "APRS RX exceeds reserved RAM");
#ifndef APRX_PTR                                   /* (tests/test_aprs_list.c puts it in ordinary memory) */
#define APRX_PTR ((ApRxState *)0x20003800u)
#endif
#define aprx (*APRX_PTR)
static const uint8_t ap_rx_regs[10] = { 0x58, 0x59, 0x5A, 0x5B, 0x5C, 0x5D, 0x5E, 0x70, 0x72, 0x3F };

static uint32_t ck_ok, ck_t;                       /* main.c's clock (half milliseconds from a hardware timer, brought up to date by ck_poll just before ap_rx_poll) */
static void ap_draw(void);
static uint32_t ap_rx_draw(void);

/* ---- the radio ---------------------------------------------------------------------------------------- */
static void ap_rx_listen(void)                     /* receive, waiting for the sync word in the polarity in use */
{
    rf_write(0x59, 0x1008u | ((uint32_t)aprx.cur << 10));
}
static void ap_rx_arm(void)                        /* modem set up and listening for a flag, counters kept */
{
    AxRx *a = &aprx.rx;
    a->prev = a->inframe = a->done = aprx.act = 0;
    ax_reset(a);
    rf_write(0x59, 0xC008);
    rf_write(0x58, 0x3F01u | ((uint32_t)(aprx.dm + 1u) << 1));   /* FFSK 1200 bit/s; dm 0 is MDC1200's mode */
    rf_write(0x70, 0);
    rf_write(0x72, 12389);
    rf_write(0x5A, 0xFEFE);                        /* seven of one level, one of the other: a run of flags */
    rf_write(0x5B, 0xFEFE);
    rf_write(0x5C, aprx.saved[4] & ~0x40u);
    rf_write(0x5D, 0xFFE0);
    rf_write(0x5E, (64u << 3) | 4u);
    rf_write(0x3F, 0x3002);
    rf_write(0x02, 0);
    ap_rx_listen();
}
static void ap_rx_retune(void)                     /* to the APRS frequency of the region chosen, then arm */
{
    aprx.fi = (uint8_t)ap_fi;
    freq = AP_F;
    mode = M_VFO;
    rf_tune();
    rf_write(0x43, 0x3028);
    ap_rx_arm();
}
static void ap_rx_resume(void)
{
    if (aprx.on)
        ap_rx_arm();
}
static uint32_t ap_rx_busy(void)                   /* main.c's listen(): 1 = the receiver stays on this frequency (no dual watch look) */
{
    return aprx.on;
}
static void ap_rx_open(void)
{
    uint8_t *p = (uint8_t *)&aprx;
    scanning = 0;                                  /* nothing else retunes now: no scan, and a look at the other side ends here */
    dw_phase = dw_cnt = dw_hit = dw_hold = 0;      /* (the tuning below puts the chip back on this side; "dual" itself is the user's) */
    for (uint32_t i = 0; i < sizeof aprx; i++) p[i] = 0;
    t_bg_stop();                                   /* the home screen's modem listener out of the way first */
    for (uint32_t i = 0; i < 10u; i++)
        aprx.saved[i] = (uint16_t)rf_read(ap_rx_regs[i]);
    aprx.save_f = freq;
    aprx.save_m = mode;
    aprx.pol = 2;                                  /* auto: see ap_rx_poll */
    aprx.on = 1;
    ap_rx_retune();
}
static void ap_rx_close(void)
{
    if (!aprx.on) return;
    aprx.on = 0;
    if (aprx.mst == APM_SENDING)                   /* left before the channel was free: not sent */
        aprx.mst = APM_IDLE;
    rf_write(0x3F, 0);
    rf_write(0x59, 0xC000);
    for (uint32_t i = 0; i < 10u; i++)
        rf_write(ap_rx_regs[i], ap_rx_regs[i] == 0x59 ? aprx.saved[i] & 0x07FFu : aprx.saved[i]);
    rf_write(0x02, 0);
    freq = aprx.save_f;
    mode = aprx.save_m;
    rf_tune();
}

/* ---- text messages -------------------------------------------------------------------------------------- */
static uint32_t ap_msg_frame(uint8_t *f)           /* ":ADDRESSEE :text" in a UI frame (tests/test_aprs_msg.c runs this very code).
                                                      No message number: the other station is not asked to acknowledge, so
                                                      nothing comes back and nothing is sent again. */
{
    uint32_t n = ap_hdr(f), i, e = 0;
    f[n++] = ':';
    for (i = 0; i < 9u; i++) {
        e |= !aprx.to[i];
        f[n++] = (uint8_t)(e ? ' ' : aprx.to[i]);
    }
    f[n++] = ':';
    for (i = 0; aprx.msg[i]; i++) f[n++] = (uint8_t)aprx.msg[i];
    return ap_fcs(f, n);
}
static void ap_msg_tick(void)                      /* once a second: send the message, when the channel is free (or after 15 s) */
{
    uint8_t f[128];
    if (aprx.mst != APM_SENDING || up_s == aprx.msec)
        return;
    aprx.msec = up_s;
    if (txing || ptt || (is_open && up_s < aprx.mdue + 15u))
        return;
    aprx.mst = ap_tx(f, ap_msg_frame(f)) ? APM_SENT : APM_NOSEND;
    if (aprx.view == APV_MSG)
        ap_rx_draw();
}

/* ---- packets heard -------------------------------------------------------------------------------------- */
static uint32_t ap_same(const char *a, const char *b)   /* the same station name (each ends at '>' or at its end) */
{
    uint32_t i = 0;
    while (i < 10u && a[i] && a[i] != '>' && a[i] == b[i]) i++;
    return (!a[i] || a[i] == '>') && (!b[i] || b[i] == '>');
}
static uint32_t ap_wfind(const char *src)          /* the place of src in the watch list; nw when it is not there */
{
    uint32_t i = 0;
    while (i < aprx.nw && !ap_same(aprx.w[i], src)) i++;
    return i;
}
static void ap_rx_prune(void)                      /* the filter is on: only watched stations and messages for me stay in the list */
{
    uint32_t k = 0;
    for (uint32_t i = 0; i < aprx.n; i++) {
        aprx.h[i].ef = (uint8_t)((aprx.h[i].ef & ~APF_WATCH) | (ap_wfind(aprx.h[i].t) < aprx.nw ? APF_WATCH : 0));
        if (aprx.fil && !(aprx.h[i].ef & APF_KEEP)) continue;
        for (uint32_t b = 0; b < sizeof(ApHeard); b++)
            ((uint8_t *)&aprx.h[k])[b] = ((uint8_t *)&aprx.h[i])[b];
        k++;
    }
    aprx.n = (uint8_t)k;
    aprx.sel = 0;
}
static void ap_rx_watch(void)                      /* P1: watch the station of the packet picked (instead of the one before), or stop watching it */
{
    uint32_t k;
    if (!aprx.n) return;
    if (ap_wfind(aprx.h[aprx.sel].t) < aprx.nw) aprx.nw = 0;
    else {
        for (k = 0; k < 9u && aprx.h[aprx.sel].t[k] && aprx.h[aprx.sel].t[k] != '>'; k++) aprx.w[0][k] = aprx.h[aprx.sel].t[k];
        aprx.w[0][k] = 0;
        aprx.nw = 1;
    }
    ap_rx_prune();
}
static const char *ap_dst(const char *t)            /* the destination call in "SRC>DST,PATH:info" */
{
    while (*t && *t != '>') t++;
    return *t ? t + 1 : t;
}
/* The list keeps AP_HN packets. A message for me is not pushed out by other traffic: the oldest packet that is
   not for me goes first, and only a list of nothing but my messages loses its oldest. */
static void ap_rx_take(void)                       /* a good frame is waiting in the deframer: into the list */
{
    AxRx *a = &aprx.rx;
    char c[7], t[AP_HL];
    uint32_t s, e, v, m = 0, i;
    a->ready = 0;
    s = ax_text(a->buf, a->fl, t, AP_HL);          /* parsed before the list is touched: a frame that is not a UI frame changes nothing */
    e = ax_info(a->buf, a->fl);
    if (!s || !e) return;
    ap_unpack(c);
    if (ap_call) m = ax_to_me((const char *)a->buf + e, a->fl - e, c, ap_ssid);   /* from the frame itself, not the cut text */
    if (aprx.fil && !m && ap_wfind(t) == aprx.nw) return;   /* the filter is on: not a station watched, and not for me */
    v = aprx.n;
    if (v >= AP_HN) {
        for (v = AP_HN - 1u; v && (aprx.h[v].ef & APF_KEEP); v--) {}
        if (aprx.h[v].ef & APF_KEEP) v = AP_HN - 1u;
    }
    for (i = (v + 1u) * sizeof(ApHeard) - 1u; i >= sizeof(ApHeard); i--)   /* entries 0..v-1 one place down */
        ((uint8_t *)aprx.h)[i] = ((uint8_t *)aprx.h)[i - sizeof(ApHeard)];
    for (i = 0; i < AP_HL; i++) aprx.h[0].t[i] = t[i];
    aprx.h[0].ef = (uint8_t)((m == 1u ? APF_ME | APF_NEW : m ? APF_NEAR | APF_NEW : 0) | (ap_wfind(t) < aprx.nw ? APF_WATCH : 0));
    aprx.h[0].ie = (uint8_t)s;
    {                                              /* which way is it from here? only for a position report, and with my own position known */
        int32_t la, lo;
        aprx.h[0].dir = (uint8_t)(ap_pos() && ax_where(ap_dst(t), (const char *)a->buf + e, a->fl - e, &la, &lo) ? ax_dir(ap_lat, ap_lon, la, lo) : 0);
    }
    if (aprx.n < AP_HN) aprx.n++;
    aprx.sel = 0;
    for (i = 0; i < aprx.n; i++)                   /* stay on the newest message I have not read */
        if (aprx.h[i].ef & APF_NEW) { aprx.sel = (uint8_t)i; break; }
    aprx.dirty = 1;
    if (m) {                                       /* a message for me: say so wherever I am in the app */
        boot_note(1200u, 60u);
        aprx.nag = up_s;
        aprx.nagn = 0;
        if (aprx.view == APV_BEACON && !ap_edit)
            aprx.view = APV_HEARD;                 /* drawn by ap_rx_poll */
    }
}
static uint32_t ap_unread(void)
{
    uint32_t k = 0;
    for (uint32_t i = 0; i < aprx.n; i++) k += (aprx.h[i].ef & APF_NEW) != 0;
    return k;
}

/* ---- screens -------------------------------------------------------------------------------------------- */
static void ap_say(uint32_t y, const char *s, uint32_t col)   /* a line in the small font at the left edge */
{
    text(&F_S8, 4, y, s, col, C_BG);
}
static void ap_row(const char *s)                  /* ln: s, then blanks to the end of the line */
{
    ln_clear(AP_ROW);
    ln_str(0, s);
}
static void ap_num(uint32_t at, uint32_t v, uint32_t n, uint32_t max)   /* into ln: v, or max when it is more, n wide */
{
    ln_num(at, v < max ? v : max, n, ' ');
}
static void ap_rx_put(uint32_t y, const char *s, uint32_t cur, uint32_t col)   /* one line, up to AP_ROW characters; cur: a cursor at its end */
{
    uint32_t i = 0;
    for (; i < AP_ROW && s[i]; i++) ln[i] = s[i];
    if (cur && i < AP_ROW) ln[i++] = '_';
    ln[i] = 0;
    ap_say(y, ln, col);
}
static void ap_wrap(uint32_t y, const char *s, uint32_t col)   /* a text, up to four lines */
{
    for (uint32_t k = 0, n = slen(s); k < 4u * AP_ROW && k < n; k += AP_ROW, y += 17u)
        ap_rx_put(y, s + k, 0, col);
}
static void ap_msg_draw(void)                      /* write a message: To, the text, and what became of the last one */
{
    static const char st[] = "OK sends it\0Waiting for channel\0Sent\0Cannot send\0Set a callsign";
    uint32_t len = slen(aprx.to);
    tool_bar("APRS MESSAGE");
    ap_say(36, "To", C_DIM);
    ap_rx_put(53, aprx.to, !aprx.foc && len < 9u, aprx.foc ? C_TEXT : C_ACCENT);
    ap_say(80, "Message", C_DIM);
    len = slen(aprx.msg);
    for (uint32_t r = 0; r < 3u; r++) {            /* the cursor goes on the row where the text ends, not on every empty one */
        uint32_t at = r * AP_ROW, cur = aprx.foc && len < 58u && len >= at && len < at + AP_ROW;
        ap_rx_put(97u + r * 17u, aprx.msg + at, cur, aprx.foc ? C_ACCENT : C_TEXT);
    }
    ap_say(160, pk(st, aprx.mst), aprx.mst == APM_SENT ? C_GREEN : aprx.mst >= APM_NOSEND ? C_ORNG : C_DIM);
    hint(4, 286, "Up/dn: To/text  *: delete");
    hint(4, 303, "OK: send (transmits!)  Back");
}
static uint32_t ap_col(uint32_t f, uint32_t other) /* for my SSID: yellow; for my call, another SSID: orange */
{
    return (f & APF_ME) ? C_YEL : (f & APF_NEAR) ? C_ORNG : other;
}
static uint32_t ap_cpy(uint32_t at, const char *s, uint32_t n)   /* into ln at `at`: up to n characters of s; the end */
{
    for (uint32_t i = 0; i < n && s[i] && at < AP_ROW; i++) ln[at++] = s[i];
    return at;
}
static uint32_t ap_len(const char *s, char stop)   /* characters before `stop` (or the end), at most 12 */
{
    uint32_t i = 0;
    while (i < 12u && s[i] && s[i] != stop) i++;
    return i;
}
static void ap_way(uint32_t at, uint32_t d)        /* into ln: N NE E SE S SW W NW for 1..8 */
{
    ap_cpy(at, &"N NEE SES SWW NW"[(d - 1u) * 2u], 2);
}
static uint32_t ap_is_msg(uint32_t i)              /* the info is ":ADDRESSEE :text" */
{
    const char *m = aprx.h[i].t + aprx.h[i].ie;
    return m[0] == ':' && m[10] == ':';
}
static const char *ap_text_of(uint32_t i)          /* the text of a packet: for a message without its addressee */
{
    return aprx.h[i].t + aprx.h[i].ie + (ap_is_msg(i) ? 11u : 0u);
}
static void ap_heard_draw(void)
{
    uint32_t y = 128, sel = aprx.sel;
    tool_bar(ap_unread() ? "MESSAGE FOR YOU" : "APRS HEARD");
    if (!aprx.n) {
        ap_say(40, "Waiting for packets on", C_DIM);
        freq_line(AP_F, 62, C_CYAN);
        for (uint32_t i = 0; i < aprx.nw; i++)
            ap_rx_put(100u + i * 17u, aprx.w[i], 0, C_YEL);
        if (!ap_call)
            ap_say(100, "No call sign: nothing flagged", C_ORNG);
    } else {
        const char *m = aprx.h[sel].t, *x = ap_text_of(sel);
        uint32_t f = aprx.h[sel].ef, col = ap_col(f, C_TEXT);
        ln_clear(AP_ROW);                          /* SRC>DST,PATH, as heard */
        ap_cpy(0, m, aprx.h[sel].ie - 1u);
        ap_say(36, ln, col);
        ap_wrap(53, x, col);
        lcd_rect(0, 121, WIDTH, 1, C_SEG);
        for (uint32_t i = 0; i < aprx.n; i++, y += 17u) {   /* the list: > the one in the detail, ! for me */
            if (i == sel || (aprx.h[i].ef & APF_ME)) lcd_rect(0, y - 4u, WIDTH, 17, i == sel ? C_SELR : C_GROUP);
            ln_clear(AP_ROW);
            ln[0] = i == sel ? '>' : ' ';
            ln[1] = (aprx.h[i].ef & APF_ME) ? '!' : (aprx.h[i].ef & APF_NEAR) ? '?' : (aprx.h[i].ef & APF_WATCH) ? '+' : ' ';
            ap_cpy(2, aprx.h[i].t, ap_len(aprx.h[i].t, '>'));
            ap_cpy(12, ap_text_of(i), 14);
            if (aprx.h[i].dir)                     /* N NE E SE S SW W NW at the right edge */
                ap_way(27, aprx.h[i].dir);
            text(&F_S8, 4, y, ln, ap_col(aprx.h[i].ef, i == sel ? C_TEXT : C_DIM), i == sel ? C_SELR : (aprx.h[i].ef & APF_ME) ? C_GROUP : C_BG);
        }
    }
    ap_row("sync     ok     bad     L");            /* L: the length of the last frame that failed its check */
    ln_num(5, aprx.syncs, 3, ' ');
    ln_num(12, aprx.rx.good, 3, ' ');
    ln_num(20, aprx.rx.bad, 3, ' ');
    ap_num(25, aprx.rx.badlen, 3, 999);
    ap_say(235, ln, C_DIM);
    ap_row("mode");
    ln[5] = (char)('1' + aprx.dm);
    ln_str(7, pk("normal\0inverted\0auto", aprx.pol));
    ln_str(16, aprx.rev ? "LSB first" : "MSB first");
    ap_say(269, ln, C_DIM);
    ap_row("norm s   ok    inv s   ok");            /* sync words and good frames by polarity: which one hears the stations */
    for (uint32_t i = 0; i < 2u; i++) {
        ap_num(6u + i * 14u, aprx.sy[i], 2, 99);
        ap_num(11u + i * 14u, aprx.okp[i], 2, 99);
    }
    ap_say(252, ln, C_DIM);
    hint(4, 286, "*:mode 3:bits #:pol");
    if (!big_text) text(&F_S8, 164, 286, "1:filter", aprx.fil ? C_YEL : C_DIM, C_BG);   /* yellow while the filter is on */
    hint(4, 303, "OK:open P1:watch P2:write");
}
/* One packet, laid out: who, what kind, where and which way (N NE E SE S SW W NW), by which path, and what it says. */
static void ap_pkt_draw(void)
{
    static const char kc[] = "!=/@:>;_`'";     /* the first character of the info says what kind of packet it is */
    static const char kn[] = "Position\0Message\0Status\0Object\0Weather\0Mic-E\0Mic-E\0Other";
    const char *m = aprx.h[aprx.sel].t, *x = m + aprx.h[aprx.sel].ie, *q = x;
    uint32_t f = aprx.h[aprx.sel].ef, col = ap_col(f, C_TEXT), i, k = 0, dist = 0, d = 0;
    int32_t la, lo;
    tool_bar("APRS PACKET");
    ln_clear(AP_ROW);
    ap_cpy(0, m, ap_len(m, '>'));                  /* who, large */
    text(&F_MED, 4, 36, ln, col, C_BG);
    while (kc[k] && kc[k] != x[0]) k++;
    ap_say(64, pk(kn, k < 4u ? 0 : k - 3u), C_DIM);    /* what */
    if (x[0] == ';') {                             /* an object: its name, which is not the sender's */
        ln_clear(AP_ROW);
        ap_cpy(0, x + 1, 9);
        text(&F_S8, 60, 64, ln, col, C_BG);
    }
    if (ax_where(ap_dst(m), x, AP_HL - aprx.h[aprx.sel].ie, &la, &lo)) {
        if (ax_p0(x)) {
            q = x + ax_p0(x);
            if (q[0] >= '0' && q[0] <= '9') {      /* where, as sent (a compressed position has no text of its own) */
                ln_clear(AP_ROW);
                ap_cpy(0, q, 8);
                ap_cpy(9, q + 9, 9);
                ap_say(81, ln, C_TEXT);
                q += 6;                            /* the comment starts 19 characters on, 13 for a compressed one */
            }
            q += 13;
        } else q = x + 9;                          /* Mic-E: the text starts after the symbol */
        if (ap_pos()) d = ax_dirx(ap_lat, ap_lon, la, lo, &dist);   /* which way and how far from here, with a fix or "My position" */
    }
    if (d) {
        ln_clear(AP_ROW);
        ap_way(0, d);
        k = udiv(dist, 5400, &i);
        ap_num(3, k, 4, 9999);
        ln_str(8, "km");
        ap_say(98, ln, col);
    }
    for (k = 0; m[k] && m[k] != ','; k++) {}       /* the way it came: the digipeaters, * the last one that repeated it */
    ap_row(m[k] ? "via" : "direct");
    if (m[k]) ap_cpy(4, m + k + 1u, aprx.h[aprx.sel].ie - k - 2u);
    ap_say(115, ln, C_DIM);
    x = q != x ? q : ap_text_of(aprx.sel);   /* what it says (after the position, for a position report), up to four lines */
    ap_wrap(132, x, col);
    hint(4, 303, "Back: the list");
}
static uint32_t ap_rx_draw(void)                   /* 1: a heard view was drawn, the app has nothing more to draw */
{
    if (aprx.view == APV_MSG) ap_msg_draw();
    else if (aprx.view == APV_HEARD) ap_heard_draw();
    else if (aprx.view == APV_PACKET) ap_pkt_draw();
    return aprx.view;
}

/* ---- the main loop and the keys ------------------------------------------------------------------------- */
static void ap_rx_poll(void)
{
    if (!aprx.on) return;
    ap_msg_tick();
    if (in_menu != SCR_APRS) return;
    if (aprx.nagn < 4u && up_s - aprx.nag >= AP_NAG && ap_unread()) {   /* a message for me still unread: remind, four times */
        aprx.nag = up_s;
        aprx.nagn++;
        boot_note(1200u, 60u);
    }
    if (txing || ptt) { aprx.rearm = 1; return; }  /* ours goes out: set the modem up again afterwards */
    if (aprx.rearm || aprx.fi != ap_fi) {          /* after a transmission, or the region was changed with * */
        aprx.rearm = 0;
        ap_rx_retune();
    }
    if (rf_read(0x0C) & 1u) {                      /* the modem has something */
        AxRx *a = &aprx.rx;
        uint32_t fl, g0 = a->good;
        for (uint32_t r = 0;;) {                   /* as long as the chip says it has more (a stalled loop leaves several fulls waiting), up to 8 x 4 words */
            rf_write(0x02, 0);
            fl = rf_read(0x02);
            if (fl & 2u) {
                aprx.syncs++;
                aprx.sy[aprx.cur]++;
                aprx.act = 1;
            }
            if (fl & 0x1002u) {
                aprx.hold = up_s + 2u;             /* a frame is coming in: no turning the polarity under it */
                aprx.ts = up_s;
            }
            if (fl & 0x1000u)
                for (uint32_t i = 0; i < 4u; i++) {
                    uint32_t w = rf_read(0x5F);
                    for (uint32_t b = 0; b < 2u; b++)
                        for (uint32_t bit = 0; bit < 8u; bit++) {
                            ax_bit(a, w >> (b * 8u + (aprx.rev ? bit : 7u - bit)));
                            if (a->ready) {        /* a frame: into the list at once, and the flag that ended it starts the next one */
                                ap_rx_take();
                                a->inframe = 1;
                                ax_reset(a);
                            }
                        }
                }
            if ((fl & 0x2000u) || ++r >= 8u || !(rf_read(0x0C) & 1u))
                break;
        }
        a->done = 0;                               /* frames that ended (good or bad) are counted; the modem keeps going */
        aprx.okp[aprx.cur] += (uint16_t)(a->good - g0);
        if ((fl & 0x2000u) || (aprx.act && !a->inframe && a->ones >= 7u)) {   /* the chip says the packet is finished, or the line went idle */
            aprx.hold = 0;
            ap_rx_arm();
        }
    } else if (aprx.act && up_s - aprx.ts >= 3u) { /* a sync that led nowhere, or the transmission ended unseen: listen for the next */
        aprx.hold = 0;
        ap_rx_arm();
    } else if (aprx.pol == 2u && !aprx.rx.inframe && up_s >= aprx.hold && (int32_t)((ck_ok ? ck_t : up_s << 11) - aprx.pt) >= 0) {
        /* Auto polarity. A run of flags is seven symbols of one level and one of the other, and which level is which
           depends on the tone the sender started from: half the stations send 11111110, half 00000001, and the sync
           word matches one of them. NRZI decoding does not care, only the sync does: so turn the polarity every
           35 ms of the clock (not of the loop passes: they take 2 ms plus whatever else the loop does) while nothing
           is coming, and a preamble of 100 ms or more is seen both ways. */
        aprx.pt = (ck_ok ? ck_t : up_s << 11) + 70u;
        aprx.cur ^= 1u;
        ap_rx_listen();
    }
    if (aprx.dirty && aprx.view == APV_HEARD && !aprx.rx.inframe) {
        aprx.dirty = 0;
        ap_rx_draw();
    }
}
static void ap_rx_type(uint32_t d)                 /* a key press in the field in use, as in call sign entry */
{
    char *b = aprx.foc ? aprx.msg : aprx.to;
    uint32_t max = aprx.foc ? 58u : 9u, n = slen(b);
    const char *set = t_taps[d];
    if (t_tapkey == d && n && t_tapleft) {
        uint32_t i = 0;
        while (set[i] && set[i] != b[n - 1u]) i++;
        b[n - 1u] = set[i] && set[i + 1u] ? set[i + 1u] : set[0];
    } else if (n < max) {
        b[n] = set[0];
        b[n + 1u] = 0;
    }
    t_tapkey = d;
    t_tapleft = 31;
}
static uint32_t ap_msg_key(uint32_t k, uint32_t d)   /* writing a message: every key is for it */
{
    char *b = aprx.foc ? aprx.msg : aprx.to;
    if (k == K_BACK) aprx.view = APV_HEARD;
    else if (d <= 9u) ap_rx_type(d);
    else if (k == K_STAR) {
        uint32_t n = slen(b);
        if (n) b[n - 1u] = 0;
        t_tapkey = 99;
    } else if (k == K_UP || k == K_DOWN) {
        aprx.foc ^= 1u;
        t_tapkey = 99;
    } else if (k == K_OK && aprx.to[0] && aprx.msg[0]) {
        if (!ap_call) aprx.mst = APM_NOCALL;
        else {                                     /* queued: ap_msg_tick sends it, and again if no ack comes */
            aprx.mdue = up_s;
            aprx.mst = APM_SENDING;
        }
    }
    return 1;
}
static uint32_t ap_rx_key(uint32_t k)              /* 1: the key was used here (and the screen drawn) */
{
    uint32_t d = k < 20u ? digit_of[k] : 0xFFu, redo = 0;
    if (!aprx.on || ap_edit)                       /* call sign entry keeps its own keys */
        return 0;
    if (aprx.view == APV_MSG)
        redo = ap_msg_key(k, d);
    else if (aprx.view == APV_PACKET) {            /* one packet: Back to the list */
        if (k == K_BACK) aprx.view = APV_HEARD;
        redo = 1;
    } else if (d == 0u) {
        aprx.view = aprx.view ? APV_BEACON : APV_HEARD;
        redo = 1;
    }
    else if (aprx.view == APV_HEARD) {
        redo = 1;
        if (k == K_P2) { aprx.view = APV_MSG; t_tapkey = 99; }
        else if (k == K_P1) ap_rx_watch();
        else if (d == 1u) {                        /* 1: show only the stations watched, or everything */
            aprx.fil ^= 1u;
            ap_rx_prune();
        }
        else if (k == K_STAR) aprx.dm = (uint8_t)(aprx.dm < 2u ? aprx.dm + 1u : 0);
        else if (k == K_HASH) {
            aprx.pol = (uint8_t)(aprx.pol < 2u ? aprx.pol + 1u : 0);
            if (aprx.pol < 2u) aprx.cur = aprx.pol;
        }
        else if (d == 3u) aprx.rev ^= 1u;           /* 3: the bit order */
        else if (k == K_OK) {                      /* OK: this packet, laid out; with none, the key is still ours (the app would send a beacon) */
            if (aprx.n) aprx.view = APV_PACKET;
        }
        else if (k == K_UP) { if (aprx.sel) aprx.sel--; }
        else if (k == K_DOWN) { if (aprx.sel + 1u < aprx.n) aprx.sel++; }
        else redo = 0;
        if (redo) aprx.h[aprx.sel].ef &= (uint8_t)~APF_NEW;   /* any key with it on screen: read */
        if (k == K_STAR || k == K_HASH || d == 3u) ap_rx_arm();
    }
    if (redo) ap_draw();
    return redo;
}
#endif
