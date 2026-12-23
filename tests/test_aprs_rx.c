#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "../src/aprs_rx.h"
/* Sender side, the same as ap_byte()/ap_bit() in src/main.c: stuffing, then NRZI (a 0 changes the tone). */
static uint8_t bits[40000]; static unsigned nb, tone, ones;
static void put(unsigned b){ if(!b) tone^=1u; bits[nb++]=(uint8_t)tone; }
static void byte_(unsigned v,int stuff){
    for(int i=0;i<8;i++,v>>=1){ put(v&1u); if(!stuff) ones=0; else if(v&1u){ if(++ones==5u){put(0);ones=0;} } else ones=0; }
}
static unsigned crc(const uint8_t*f,unsigned n){ return ax_crc(f,n)^0xFFFFu; }
static unsigned frame(uint8_t*f,const char*dst,const char*src,int ssid,const char*path,const char*info){
    unsigned n=0; const char*c;
    for(int i=0;i<6;i++) f[n++]=(uint8_t)((dst[i]?dst[i]:' ')<<1);
    f[n++]=0x60;
    for(int i=0;i<6;i++) f[n++]=(uint8_t)((i<(int)strlen(src)?src[i]:' ')<<1);
    f[n++]=(uint8_t)(0x60|(ssid<<1)|(path?0:1));
    if(path){ for(int i=0;i<6;i++) f[n++]=(uint8_t)((i<(int)strlen(path)?path[i]:' ')<<1); f[n++]=(uint8_t)(0x60|1|0x80); }
    f[n++]=3; f[n++]=0xF0;
    for(c=info;*c;c++) f[n++]=(uint8_t)*c;
    unsigned x=crc(f,n); f[n++]=(uint8_t)x; f[n++]=(uint8_t)(x>>8);
    return n;
}
static void send(const uint8_t*f,unsigned n,unsigned flags){
    for(unsigned i=0;i<flags;i++) byte_(0x7E,0);
    for(unsigned i=0;i<n;i++) byte_(f[i],1);
    for(unsigned i=0;i<3;i++) byte_(0x7E,0);
}
static void reset(void){ nb=tone=ones=0; }
static void feed(AxRx*a,unsigned inv){ for(unsigned i=0;i<nb;i++) ax_bit(a,bits[i]^inv); }
static void expect(AxRx*a,const char*want){
    char t[160];
    assert(a->ready);
    assert(ax_text(a->buf,a->fl,t,sizeof t));
    if(strcmp(t,want)){printf("got  %s\nwant %s\n",t,want);assert(0);}
    a->ready=0;
}
int main(void){
    uint8_t f[300]; unsigned n; AxRx a;
    /* what the APRS app sends */
    memset(&a,0,sizeof a); reset();
    n=frame(f,"APZUV3","N0CALL",7,"WIDE1",">hello");
    send(f,n,45); feed(&a,0);
    expect(&a,"N0CALL-7>APZUV3,WIDE1*:>hello"); assert(a.good==1&&a.bad==0);
    /* inverted line: all bits flipped is the same frame (NRZI cares only about changes) */
    memset(&a,0,sizeof a); feed(&a,1); expect(&a,"N0CALL-7>APZUV3,WIDE1*:>hello");
    /* long runs of ones and 0x7E in the payload: stuffing */
    memset(&a,0,sizeof a); reset();
    n=frame(f,"APRS","K1ABC",0,0,"!~~~~\xff\xff\x7e\x7e\x7e~~~");
    send(f,n,20); feed(&a,0);
    assert(a.ready&&a.fl==n-2&&!memcmp(a.buf,f,n-2)); a.ready=0;
    /* one flipped bit: bad check, nothing shown */
    memset(&a,0,sizeof a); reset();
    n=frame(f,"APRS","K1ABC",0,0,"=4903.50N/07201.75W-test");
    send(f,n,10);
    bits[10*8+40]^=1; /* inside the frame */
    feed(&a,0); assert(!a.ready&&a.good==0&&a.bad>=1);
    /* two frames sharing flags, with the first read before the second arrives */
    memset(&a,0,sizeof a); reset();
    n=frame(f,"APRS","AA1AA",1,0,":N0CALL-7 :hi{1"); send(f,n,10);
    n=frame(f,"APRS","BB2BB",0,0,">second"); send(f,n,0);
    for(unsigned i=0;i<nb;i++){ ax_bit(&a,bits[i]); if(a.ready){ char t[160]; unsigned s=ax_text(a.buf,a.fl,t,sizeof t); static int k; if(!k++){assert(!strncmp(t,"AA1AA-1>",8)); assert(ax_to_me(t+s,(unsigned)strlen(t+s),"N0CALL",7)==1); assert(ax_to_me(t+s,(unsigned)strlen(t+s),"N0CALL",0)==2); assert(!ax_to_me(t+s,(unsigned)strlen(t+s),"N0CAL",7));} else assert(!strncmp(t,"BB2BB>",6)); a.ready=0; } }
    assert(a.good==2);
    /* a bad frame is counted and tells the caller (done); short noise between flags is not counted */
    memset(&a,0,sizeof a); reset();
    n=frame(f,"APRS","K1ABC",0,0,"=4903.50N/07201.75W-test");
    send(f,n,10); bits[10*8+40]^=1; feed(&a,0);
    assert(a.bad==1&&a.done&&!a.ready);
    assert(a.badlen==n);                       /* the length of the frame that failed, with its check */
    memset(&a,0,sizeof a); reset();
    for(int i=0;i<3;i++) byte_(0x7E,0);
    for(int i=0;i<6;i++) byte_(0x55,1);        /* 6 bytes of junk, then flags */
    for(int i=0;i<3;i++) byte_(0x7E,0);
    feed(&a,0); assert(a.bad==0&&a.good==0&&!a.done);
    /* noise and idle never make a frame */
    memset(&a,0,sizeof a); for(unsigned i=0;i<20000;i++) ax_bit(&a,(i*2654435761u)>>13&1u); assert(!a.ready);
    /* who a message is for: case, padding, -0, other SSID, other call */
    {
        static const struct { const char *info, *call; unsigned ssid, want; } t[] = {
            { ":N0CALL-7 :hi{1", "N0CALL", 7, 1 },   { ":n0call-7 :hi", "N0CALL", 7, 1 },     { ":N0CALL-7:hi", "N0CALL", 7, 1 },
            { ":N0CALL   :hi", "N0CALL", 0, 1 },     { ":N0CALL-0 :hi", "N0CALL", 0, 1 },     { ":N0CALL-0 :hi", "N0CALL", 7, 2 },
            { ":N0CALL-9 :hi", "N0CALL", 7, 2 },     { ":N0CALL-15:hi", "N0CALL", 15, 1 },    { ":N0CALL :hi", "N0CALL", 7, 2 },
            { ":N0CALM-7 :hi", "N0CALL", 7, 0 },     { ":N0CAL-7  :hi", "N0CALL", 7, 0 },     { ":N0CALLX-7:hi", "N0CALL", 7, 0 },
            { ":N0CALL-7x:hi", "N0CALL", 7, 0 },     { ":N0CALL-  :hi", "N0CALL", 7, 2 },     { ":N0CALL-123:hi", "N0CALL", 7, 0 },
            { ":BLN1     :hi", "N0CALL", 7, 0 },     { ">status", "N0CALL", 7, 0 },           { ":N0CALL-7", "N0CALL", 7, 0 },
            { "", "N0CALL", 7, 0 },
        };
        for (unsigned i = 0; i < sizeof t / sizeof *t; i++)
            if (ax_to_me(t[i].info, (unsigned)strlen(t[i].info), t[i].call, t[i].ssid) != t[i].want) { printf("to_me case %u\n", i); assert(0); }
    }
    /* a long digipeater path: the addressee is still found (the text shown is cut, the frame is not) */
    memset(&a,0,sizeof a); reset();
    n=frame(f,"APRS","AA1AA",1,"WIDE1",":N0CALL-7 :hi{1"); send(f,n,10); feed(&a,0);
    assert(a.ready); { unsigned e=ax_info(a.buf,a.fl); assert(e && ax_to_me((const char*)a.buf+e,a.fl-e,"N0CALL",7)==1); }
    /* positions and the way to them (no division in the firmware: ax_pos and ax_dir use none) */
    {
        int32_t la, lo;
        const char *ok = "!4903.50N/07201.75W-test";
        assert(ax_pos(ok, (unsigned)strlen(ok), &la, &lo) && la == 49 * 600000 + 3 * 10000 + 5000 && lo == -(72 * 600000 + 1 * 10000 + 7500));
        ok = "@092345z4903.50S/07201.75E>x"; assert(ax_pos(ok, (unsigned)strlen(ok), &la, &lo) && la < 0 && lo > 0);
        ok = "=4903.50N/07201.75W"; assert(ax_pos(ok, (unsigned)strlen(ok), &la, &lo));
        ok = "`(#f>/>comment"; assert(ax_mice("332UVT", ok, (unsigned)strlen(ok), &la, &lo) && la == 33 * 600000 + 25 * 10000 + 6400 && lo == -(112 * 600000 + 7 * 10000 + 7400));   /* Mic-E: 33 25.64 N 112 07.74 W */
        assert(ax_where("332UVT", ok, (unsigned)strlen(ok), &la, &lo) && ax_where("APRS", "!4903.50N/07201.75W", 19, &la, &lo));
        ok = "`(#f>/>"; assert(!ax_mice("332UV4", ok, (unsigned)strlen(ok), &la, &lo));          /* too short */
        ok = "`(#f>/>x"; assert(!ax_mice("APRS", ok, (unsigned)strlen(ok), &la, &lo) && !ax_mice("332UV", ok, 8, &la, &lo));   /* not a Mic-E destination */
        ok = "`(#f>/>xx"; assert(ax_mice("332UV4", ok, 9, &la, &lo) && lo > 0 && ax_mice("332UVT", ok, 9, &la, &lo) && lo < 0);   /* 6th character: 0-9 east, P-Z west */
        ok = "`(#f>/>xx"; assert(ax_mice("332L64", ok, 9, &la, &lo) && la < 0);                   /* 4th character L: south */
        ok = "=/5L!!<*e7>7P["; assert(ax_pos(ok, (unsigned)strlen(ok), &la, &lo));           /* the compressed example of the APRS spec: 49.5N 72.75W */
        assert(la > 29700000 - 200 && la < 29700000 + 200 && lo < -43650000 + 200 && lo > -43650000 - 200);
        ok = "!/!!!!!!!!!>  "; assert(ax_pos(ok, (unsigned)strlen(ok), &la, &lo) && la == 54000000 && lo == -108000000);   /* the corners: 90N 180W */
        ok = "!/{{{{{{{{>7P["; assert(ax_pos(ok, (unsigned)strlen(ok), &la, &lo) && la < -53000000 && lo > 107000000);       /* the other end */
        ok = ";LEADER   *092345z4903.50N/07201.75W>x"; assert(ax_pos(ok, (unsigned)strlen(ok), &la, &lo) && la == 49 * 600000 + 3 * 10000 + 5000);   /* an object */
        ok = ";LEADER   _092345z/5L!!<*e7>7P["; assert(ax_pos(ok, (unsigned)strlen(ok), &la, &lo) && la > 29700000 - 200 && la < 29700000 + 200);   /* a compressed object */
        ok = "!4903.  N/07201.  W-x"; assert(ax_pos(ok, (unsigned)strlen(ok), &la, &lo) && la == 49 * 600000 + 3 * 10000 && lo == -(72 * 600000 + 10000));   /* ambiguity */
        for (const char *bad = "x"; ; ) {
            static const char *const no[] = { ">status", "!/5L!!<*e7>{?", "!49O3.50N/07201.75W-", "!4903.50X/07201.75W-", "!4903.50N/07201.75Q-", "!4903,50N/07201.75W-", "!4903.50N/07201.75", ":N0CALL   :hi", "", "!" };
            for (unsigned i = 0; i < sizeof no / sizeof *no; i++) assert(!ax_pos(no[i], (unsigned)strlen(no[i]), &la, &lo));
            (void)bad; break;
        }
        /* from 45N 72W: a point 1 degree away in each direction (a degree of longitude is 0.7 of one of latitude here) */
        { const int32_t d = 600000, A = 45 * d, B = -72 * d, dl = (int32_t)(d * 10 / 7);
          assert(ax_dir(A, B, A + d, B) == 1 && ax_dir(A, B, A + d, B + dl) == 2 && ax_dir(A, B, A, B + dl) == 3 && ax_dir(A, B, A - d, B + dl) == 4);
          assert(ax_dir(A, B, A - d, B) == 5 && ax_dir(A, B, A - d, B - dl) == 6 && ax_dir(A, B, A, B - dl) == 7 && ax_dir(A, B, A + d, B - dl) == 8);
          assert(ax_dir(A, B, A, B) == 0);
          { uint32_t r;                                                       /* distances: 45N 72W to 46N 71W is about 135 km, a degree of latitude 111 km */
            ax_dirx(A, B, A + d, B + dl, &r); assert(r / 5400u >= 125u && r / 5400u <= 145u);
            ax_dirx(A, B, A + d, B, &r); assert(r / 5400u >= 104u && r / 5400u <= 118u);
            ax_dirx(A, B, A, B, &r); assert(r == 0); }
          assert(ax_dir(A, B, A + d / 8, B + 2 * dl) == 3 && ax_dir(A, B, A + 2 * d, B + dl / 8) == 1);        /* near an axis: not a diagonal */
          }
        { const int32_t d = 600000; assert(ax_dir(0, 0, d, d) == 2 && ax_dir(-50 * d, 0, -50 * d + d, d * 6) == 3 && ax_dir(70 * d, 0, 71 * d, 4 * d) == 2); }
    }
    puts("ok");
    return 0;
}
