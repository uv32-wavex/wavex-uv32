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
    assert(pl_from_old(0) == 2 && pl_from_old(1) == 3 && pl_from_old(2) == 5 && pl_from_old(3) == 2);   /* Low 1W, Mid 2.5W, High 10W */
    assert(pl_cap(0) == 0 && pl_cap(1) == 1 && pl_cap(2) == 2 && pl_cap(5) == 2);
    assert(pl_word_level(1, 0) == 0 && pl_word_level(6, 2) == 5 && pl_word_level(4, 1) == 3);   /* saved level, old field agrees */
    assert(pl_word_level(1, 2) == 5 && pl_word_level(6, 0) == 2);   /* an older build changed Low/Mid/High since: that wins */
    assert(pl_old(0) == 0 && pl_old(2) == 0 && pl_old(3) == 1 && pl_old(4) == 2 && pl_old(5) == 2);
    assert(pl_word_level(0, 1) == 3 && pl_word_level(7, 2) == 5 && pl_word_level(0xFFFF, 0) == 2);
    assert(pl_reg(99, 46267500) == pl_tab[4][PL_1W]);
    assert(pl_reg(4, 14400000) == pl_tab[0][4] && pl_reg(0, 43300000) == pl_tab[3][0]);
    assert(pl_reg(5, 15182000) == pl_tab[1][5]);
    for (unsigned b = 0; b < 5; b++)                  /* 10W never asks for less bias than 5W (it is the band's maximum) */
        assert((pl_tab[b][5] >> 8) >= (pl_tab[b][4] >> 8));
    assert(!strcmp(pl_name[0], "0.1W") && !strcmp(pl_name[3], "2.5W") && !strcmp(pl_name[5], "10W"));
    printf("power_levels OK\n");
    return 0;
}
