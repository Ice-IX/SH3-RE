"""Write Sound/mpglib/tabinit.cpp (the window table values come from build/p11/intwin.txt, gen_tab.py's
dump of the original's double table: the ISO reference decoder's window values, 9 decimals)."""
import os
tab = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'intwin.txt')).read().rstrip().rstrip(',')
src = r'''// tabinit.cpp - mpglib: the synthesis tables (mpglib.h).  mpglib's tabinit.c, with the window given as the
// ISO reference decoder's double values (intwinbase[] / 65536 rounded to 9 decimals: the original's table)
// instead of mpglib's integers.
#include <math.h>
#include "mpglib.h"

#define M_PI 3.14159265358979323846

// .bss in the original's order (explicit zero initialisers: definition order, re/docs/cl-data-order.md)
static real cos4[1] = { 0 }, cos8[2] = { 0 }, cos16[4] = { 0 }, cos32[8] = { 0 }, cos64[16] = { 0 };
real decwin[512 + 32] = { 0 };
real *pnts[] = { cos64, cos32, cos16, cos8, cos4 };

static const double intwinbase[257] = {
%s
};

// FUNCTION: SOUND 0x1000e510
void make_decode_tables(long scaleval)
{
    int i, j, k, kr, divv;
    real *table, *costab;

    for (i = 0; i < 5; i++) {
        kr = 0x10 >> i;
        divv = 0x40 >> i;
        costab = pnts[i];
        for (k = 0; k < kr; k++)
            costab[k] = 1.0 / (2.0 * cos(M_PI * ((double)k * 2.0 + 1.0) / (double)divv));
    }

    table = decwin;
    scaleval = -scaleval;
    for (i = 0, j = 0; i < 256; i++, j++, table += 32) {
        if (table < decwin + 512 + 16)
            table[16] = table[0] = scaleval * intwinbase[j];
        if (i %% 32 == 31)
            table -= 1023;
        if (i %% 64 == 63)
            scaleval = -scaleval;
    }
    for (/* i=256 */; i < 512; i++, j--, table += 32) {
        if (table < decwin + 512 + 16)
            table[16] = table[0] = scaleval * intwinbase[j];
        if (i %% 32 == 31)
            table -= 1023;
        if (i %% 64 == 63)
            scaleval = -scaleval;
    }
}
''' % tab
open(r'E:\SH3\src\silenthunter_root\silenthunter3\src\Sound\mpglib\tabinit.cpp', 'w', newline='\n').write(src)
