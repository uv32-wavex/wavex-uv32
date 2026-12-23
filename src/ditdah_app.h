#if WX_DITDAH
/* DitDah (WX_DITDAH=1 builds only, experimental): type a short message on the keypad and send it in Morse
   on the frequency in use, and read the Morse that comes in. ditdah.h makes the timing and reads the
   pulses (tested on a computer by tests/test_ditdah.c); this file is the screen, the keys and the radio.
   Sending: the carrier stays up for the whole message; a 700 Hz tone from tone generator 1 is keyed on
   and off (the audio path is muted between elements, as the roger beep does its pauses).
   Receiving: the chip's tone detector is set to 700 Hz and register 0x0C bit 10 is read every main-loop
   pass (~2-3 ms), as vo_step() does for the VOR ident. The squelch bit (0x0C bit 1) is not used: its hang
   time is tuned for voice and lags dot-length tones. The other station has to send 700 Hz, and a channel
   with CTCSS or DCS squelch cannot be used.
   Decoding runs at 5 and 10 wpm only: the chip's tone correlator integrates for ~300-400 ms, so shorter
   elements cannot be told apart. At 15 wpm and up the radio still receives, the status line says
   "listening", and decoder and watchdog are skipped. Sending works at all of 5-25 wpm.
   Dual watch must be off: it moves the receiver to the other side every so often. The speed is not kept
   (see docs/FEATURES.md); it is 5 wpm each time the app opens. */
#define DD_MSG 32u
static DdRx dd_r;
static char dd_msg[DD_MSG + 1];
static uint8_t dd_len, dd_wpm, dd_key, dd_cyc, dd_blk, dd_done;
static uint32_t dd_kt, dd_seen, dd_ms;
static DdWatch dd_watch;                           /* squelch-break watchdog, see dd_watch_tick() */
static uint32_t udiv_dot(uint32_t w)
{
    uint32_t r;
    return udiv(1200u, w, &r);
}
#define DD_DOT (udiv_dot(dd_wpm))
static void dd_arm(void)                           /* the tone detector on 700 Hz: found as four times 175 Hz (175 x 20.65 = 0x0E1E) */
{
    rf_write(0x51, 0x944A);
    rf_write(0x07, 0x0E1E);
    rf_write(0x52, 0x0049);
}
static void dd_rows(void)                          /* what was heard, one line: the latest 20 characters */
{
    char b[21];
    uint32_t n = dd_r.len, a = n > 20u ? n - 20u : 0, i;
    for (i = 0; a + i < n; i++)
        b[i] = dd_r.txt[a + i];
    b[i] = 0;
    lcd_rect(0, 176u, WIDTH, 23, C_BG);
    text(&F_MED, 4, 176u, b, C_ACCENT, C_BG);
}
static void dd_msgline(void)
{
    char b[21];
    uint32_t a = dd_len > 19u ? dd_len - 19u : 0, i;
    b[0] = '>';
    for (i = 0; a + i < dd_len; i++)
        b[1u + i] = dd_msg[a + i];
    b[1u + i] = '_';
    b[2u + i] = 0;
    lcd_rect(0, 236, WIDTH, 23, C_BG);
    text(&F_MED, 4, 236, b, C_TEXT, C_BG);
}
static void dd_status(const char *s, uint32_t c)
{
    lcd_rect(0, 150, WIDTH, 23, C_BG);
    text_c(&F_MED, 150, s, c, C_BG);
}
static void dd_state(void)                         /* the line under the frequency */
{
    if (dual)
        dd_status("DUAL WATCH IS ON", C_ORNG);
    else if (rx_tone() || rx_dcs())
        dd_status("TONE SQUELCH SET", C_ORNG);
    else if (!ck_ok)
        dd_status("NO CLOCK: RX OFF", C_ORNG);
    else if (dd_done)
        dd_status("sent", C_GREEN);
    else if (dd_wpm <= 10u)                        /* decode runs at 5 and 10 wpm */
        dd_status("listening + decoding", C_DIM);
    else                                            /* 15 wpm+: receiving, not decoding (not an error) */
        dd_status("listening", C_DIM);
}
static void dd_top(void)                           /* the frequency and the side, drawn by the home screen's routines */
{
    uint32_t m = in_menu, x, r;
    char w[8] = "10 wpm";
    rcard(6, 30, 228, 116, C_TILE);
    text(&F_S8, 16, 36, "DitDah", C_DIM, C_TILE);
    in_menu = 0;                                   /* draw_freq draws on the home screen only */
    draw_freq();
    in_menu = m;
    x = pill(14, ab ? "B" : "A", C_GROUP);
    w[0] = (char)('0' + udiv(dd_wpm, 10, &r));
    w[1] = (char)('0' + r);
    pill(x, dd_wpm < 10u ? w + 1 : w, C_GROUP);
}
static void dd_open(void)
{
    if (mode == M_FM)
        set_mode(before_fm);
    in_menu = SCR_DITDAH;
    dd_len = dd_key = dd_done = 0;
    dd_msg[0] = 0;
    dd_wpm = 5;                                    /* 5 wpm: the most reliable RX speed */
    dd_init(&dd_r, DD_DOT);
    dd_seen = 0;
    dd_watch.n = 0;
    dd_blk = 2;                                    /* not a real state: the first poll sets the receiver up */
    lcd_clear();
    status_top(0);
    dd_top();
    dd_state();
    dd_rows();
    text_c(&F_S8, 200, "listens/sends 700 Hz tone", C_DIM, C_BG);  /* the pitch the other station needs */
    dd_msgline();
    text_c(&F_S8, 262, "2-9,0 letter/digit  *: del", C_DIM, C_BG);
    text_c(&F_S8, 280, "OK: send  #: speed", C_DIM, C_BG);
    text_c(&F_S8, 298, "back: leave", C_DIM, C_BG);
}
static uint32_t dd_cb(uint32_t on, uint32_t ms, void *x)
{
    (void)x;
    rf_write(0x50, on ? 0x3B20 : 0xBB20);
    rf_write(0x70, on ? 0xC200 : 0x0000);
    delay_ms(ms);
    dd_ms += ms;
    return scan() == K_BACK || tx_scans + (dd_ms >> 4) >= TX_LIMIT;     /* Back stops it; so does the 3 minute limit */
}
static void dd_tx(void)
{
    uint32_t r50;
    if (!dd_len || dual || !tx_ok()) {
        dd_status(dual ? "DUAL WATCH IS ON" : "No TX here", C_ORNG);
        return;
    }
    dd_status("SENDING", C_RED);
    r50 = rf_read(0x50);
    tx_plain_ = 1;                                 /* keep tx_start() off the CTCSS/DCS/auto-tone
                                                       registers (0x51/0x07/0x52): dd_arm() sets them to 700 Hz
                                                       for receiving, and tx_start() would overwrite them
                                                       before our own tone. As ap_send() does. */
    tx_start();
    tx_plain_ = 0;
    rf_write(0x30, 0xC3FA);                        /* microphone off, the tone generator feeds the transmitter */
    rf_write(0x71, 7227);                          /* 700 Hz x 10.3245 */
    rf_write(0x50, 0xBB20);
    delay_ms(150);                                 /* the carrier first */
    dd_ms = 0;
    dd_send(dd_msg, DD_DOT, dd_cb, 0);
    rf_write(0x50, 0xBB20);
    rf_write(0x70, 0x0000);
    delay_ms(40);
    rf_write(0x50, r50);
    tx_scans += dd_ms >> 4;
    if (tx_scans >= TX_LIMIT)
        tx_spent = 1;
    tx_stop();                                     /* back to receiving (rf_tune) */
    dd_done = 1;
    dd_blk = 2;                                    /* the detector set again */
    dd_init(&dd_r, DD_DOT);
    dd_state();
}
static void dd_poll(void)                          /* called every main-loop pass, see main.c */
{
    uint32_t b = dual | ((rx_tone() | rx_dcs()) ? 2u : 0) | (ck_ok ? 0 : 4u), r;
    if (txing)
        return;
    if (b != dd_blk) {
        if (dd_blk == 2u || !b) {
            dd_arm();
            dd_r.on = 0;
        }
        dd_blk = (uint8_t)b;
        dd_state();
    }
    if (b)
        return;
    if (dd_wpm > 10u)                              /* no decode above 10 wpm: see the file header */
        return;
    if (dd_watch_tick(&dd_watch, is_open, dd_r.on)) {  /* squelch open, no tone for ~2 s: re-prime the gain */
        rf_agc_reprime();
        dd_arm();                                   /* the re-prime overwrites the detector registers */
        dd_r.on = 0;
    }
    r = rf_read(0x0C);
    dd_step(&dd_r, (r & 0x0400u) != 0, ck_t >> 1);     /* tone bit alone, as vo_step() reads it for VOR */
    if (dd_r.nout != dd_seen) {
        dd_seen = dd_r.nout;
        dd_rows();
    }
}
static void dd_key_in(uint32_t k)
{
    /* Multi-tap as in the text tool's t_taps[]: each key's own digit is the last stop of its cycle (key 1 has
       no letters, so it types 1 at once; key 0 cycles space, 0). */
    static const char *const grp[10] = { " 0", "1", "abc2", "def3", "ghi4", "jkl5", "mno6", "pqrs7", "tuv8", "wxyz9" };
    uint32_t d = k < 20u ? digit_of[k] : 0xFFu;
    if (k == K_BACK) {
        tool_close();
        return;
    }
    dd_done = 0;
    if (k == K_OK)
        dd_tx();
    else if (k == K_STAR) {
        if (dd_len)
            dd_msg[--dd_len] = 0;
        dd_key = 0;
        dd_msgline();
    } else if (k == K_HASH) {
        dd_wpm = (uint8_t)(dd_wpm >= 25u ? 5u : dd_wpm + 5u);
        dd_init(&dd_r, DD_DOT);
        dd_seen = 0;
        dd_top();
        dd_rows();
    } else if (d <= 9u) {
        const char *g = grp[d];
        uint32_t n = slen(g);
        if (d == dd_key && dd_len && n > 1u && ck_t - dd_kt < 2000u) {     /* the same key again soon: the next letter on it */
            dd_cyc = (uint8_t)(dd_cyc + 1u < n ? dd_cyc + 1u : 0);
            dd_msg[dd_len - 1u] = g[dd_cyc];
        } else if (dd_len < DD_MSG) {
            dd_cyc = 0;
            dd_msg[dd_len++] = g[0];
            dd_msg[dd_len] = 0;
        }
        dd_key = (uint8_t)d;
        dd_kt = ck_t;
        dd_msgline();
    }
    if (in_menu == SCR_DITDAH && !txing)
        dd_state();
}
#endif
