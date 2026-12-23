#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "../src/aprs_rx.h"
static uint32_t ap_call, ap_ssid;
static struct { char to[10], msg[59]; } aprx;
static uint32_t udiv(uint32_t n, uint32_t d, uint32_t *r) { *r = n % d; return n / d; }
#include "fns.h"
static void show(const uint8_t *f, unsigned n, const char *want)
{
    char t[160];
    assert(ax_crc(f, n) == 0xF0B8u);                 /* the check the receiver requires */
    assert(ax_text(f, n - 2u, t, sizeof t));
    if (strcmp(t, want)) { printf("got  %s\nwant %s\n", t, want); assert(0); }
}
int main(void)
{
    uint8_t f[128]; unsigned n;
    ap_call = 1; ap_ssid = 7;                         /* ap_unpack: base 37 call, "N0CALL" */
    { uint32_t v = 0; const char *c = "N0CALL"; for (int i = 0; i < 6; i++) v = v * 37u + (uint32_t)(c[i] >= 'A' ? c[i] - 'A' + 11 : c[i] - '0' + 1); ap_call = v; }
    strcpy(aprx.to, "K1ABC-7"); strcpy(aprx.msg, "HELLO 73");
    n = ap_msg_frame(f);
    show(f, n, "N0CALL-7>APZUV3,WIDE1-1,WIDE2-1::K1ABC-7  :HELLO 73");
    strcpy(aprx.to, "WB4XYZ"); memset(aprx.msg, 'A', 58); aprx.msg[58] = 0;
    n = ap_msg_frame(f); assert(n < 128u);
    { char want[200]; snprintf(want, sizeof want, "N0CALL-7>APZUV3,WIDE1-1,WIDE2-1::WB4XYZ   :%s", aprx.msg); show(f, n, want); }
    puts("ok");
    return 0;
}
