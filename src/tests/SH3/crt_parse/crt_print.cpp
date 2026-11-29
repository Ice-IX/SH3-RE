// crt_print.cpp -- one side of the float-to-text differential (run_crt_parse.py --print, stage 3a WP6): the
// printf formats sh3.exe and FileManager use to write floats into saves and data files (CIniFile::
// SetPrivateProfileFloat / Double "%f", CMapPoint::ToString "%.2f", SimData's storm "%f,%f").  Built by VC7.1
// (msvcr71.dll) and by VS2022 (UCRT).  stdin: one double per line as 16 hex digits (its bits); stdout per value:
// "%f" | "%.2f" | "%f" of the value rounded to float, then the same three again: by MSVCR71 in the VC7.1 build, by
// SH3/Crt71Fmt.h's MSVCR71 emulation in the VS2022 build.
#include <stdio.h>
#include <string.h>
#if _MSC_VER >= 1900
#include "../../../silenthunter_root/silenthunter3/src/SH3/Crt71Fmt.h"
#endif

static int Hex(int c) { return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10; }

int main()
{
    static char line[256];
    while (fgets(line, sizeof line, stdin)) {
        unsigned __int64 b = 0;
        for (int i = 0; i < 16; i++)
            b = b * 16 + Hex(line[i]);
        double d;
        memcpy(&d, &b, 8);
        volatile float f = (float)d;     // volatile: VC7.1 would keep the unrounded x87 value
        double fd = f;
        printf("%f|%.2f|%f|", d, d, fd);
#if _MSC_VER >= 1900
        static char x[400], y[400], z[400];
        printf("%s|%s|%s\n", Crt71FormatFixed(x, d, 6), Crt71FormatFixed(y, d, 2), Crt71FormatFixed(z, fd, 6));
#else
        printf("%f|%.2f|%f\n", d, d, fd);
#endif
    }
    return 0;
}
