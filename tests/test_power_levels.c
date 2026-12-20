#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "../src/power_levels.h"
int main(void)
{
    assert(pl_band(13600000) == 0 && pl_band(14400000) == 0 && pl_band(14799999) == 0);   /* 144 row */
    assert(pl_band(14800000) == 1 && pl_band(15182000) == 1 && pl_band(19000000) == 1);   /* 151.82 (MURS) row */
    assert(pl_band(22000000) == 2 && pl_band(26000000) == 2 && pl_band(30000000) == 2);
    assert(pl_band(40000000) == 3 && pl_band(44999999) == 3);
    assert(pl_band(45000000) == 4 && pl_band(46267500) == 4 && pl_band(52000000) == 4);
    assert(pl_from_old(0) == 2 && pl_from_old(1) == 3 && pl_from_old(2) == 5 && pl_from_old(3) == 2);   /* Low 1W, Mid 2.5W, High Max */
    assert(pl_cap(0) == 0 && pl_cap(1) == 1 && pl_cap(2) == 2 && pl_cap(5) == 2);
    for (unsigned b = 0; b < 5; b++)                  /* the measured levels step up */
        for (unsigned l = 1; l < PL_MAX; l++)
            assert(pl_bias[b][l] > pl_bias[b][l - 1]);
    /* calibration: the test radio's own factory Low / High bias at 144, 151.82, 220, 433, 462 MHz */
    static const unsigned f5[5] = { 14400000, 15182000, 22000000, 43300000, 46200000 };
    static const unsigned gain[5][5] = { { 0xD7, 0xD7, 0xD7, 0xD7, 0xD7 }, { 0xD7, 0xD7, 0xD7, 0xD7, 0xD7 },
        { 0xC7, 0xC7, 0xD7, 0xD7, 0xD7 }, { 0xD7, 0xD7, 0xD7, 0xD7, 0xD7 }, { 0xD7, 0xD7, 0xD7, 0xD7, 0xD7 } };
    static const unsigned lo5[5] = { 0x73, 0x73, 0x84, 0x73, 0x73 }, hi5[5] = { 0xD7, 0xDC, 0xA0, 0xDC, 0xDC };
    for (unsigned b = 0; b < 5; b++)
        for (unsigned l = 0; l < PL_N; l++) {
            unsigned r = pl_cal(l, f5[b], lo5[b], hi5[b]);
            if (l == PL_MAX || (b == 2 && l >= 3))   /* Max, and 2.5W / 5W on 220 (above its factory High): factory High */
                assert(r == (hi5[b] << 8 | 0xFFu) && pl_used(l, f5[b], lo5[b], hi5[b]) == PL_MAX);
            else                                   /* else exactly what was measured on that radio */
                assert(r == (pl_bias[b][l] << 8 | gain[b][l]) && pl_used(l, f5[b], lo5[b], hi5[b]) == l);
        }
    assert(pl_cal(2, 14400000, 0x77, 0xD7) == ((0x67u + 4u) << 8 | 0xD7u));   /* a radio whose Low is 4 higher: 4 more bias */
    assert(pl_cal(1, 43300000, 0x6B, 0xDC) == ((0x59u - 8u) << 8 | 0xD7u));
    assert(pl_cal(0, 22000000, 0x70, 0xA0) == 0x00C7u);                  /* never below bias 0 */
    assert(pl_cal(4, 46200000, 0x73, 0xB0) == 0xB0FFu && pl_used(4, 46200000, 0x73, 0xB0) == PL_MAX);   /* 5W at B6 > B0 */
    /* no table: the measured values, Max = 9.0's own fallback High 0xC8FF, nothing above it */
    assert(pl_cal(PL_MAX, 14400000, 0, 0) == 0xC8FFu && pl_cal(4, 14400000, 0, 0) == 0xA0D7u);
    assert(pl_cal(4, 22000000, 0, 0) == 0xC8FFu && pl_cal(3, 22000000, 0, 0) == 0xA3D7u);
    for (unsigned b = 0; b < 5; b++)                  /* the levels never step down */
        for (unsigned l = 1; l < PL_N; l++)
            assert((pl_cal(l, f5[b], lo5[b], hi5[b]) >> 8) >= (pl_cal(l - 1, f5[b], lo5[b], hi5[b]) >> 8));
    assert(!strcmp(pl_name[0], "0.1W") && !strcmp(pl_name[3], "2.5W") && !strcmp(pl_name[5], "Max"));
    printf("power_levels OK\n");
    return 0;
}
