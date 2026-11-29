// crt_parse.cpp -- one side of the data-file parse differential (run_crt_parse.py, stage 3a WP6): every field of
// the game's text data files through the parsers the game uses on them.  Built twice from this source: by VC7.1
// against msvcr71.dll (msvcrt.lib of VS.NET 2003) and by the pinned VS2022 toolset against the UCRT.
// stdin: one field per line, hex-encoded.  stdout per field: atof's double (bits), (float)atof (bits),
// sscanf "%f" (count, float bits), sscanf "%g" (count, float bits), strtod's end offset.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int Hex(int c) { return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10; }

int main()
{
    static char line[8192], s[4096];
    while (fgets(line, sizeof line, stdin)) {
        int n = 0;
        for (int i = 0; line[i] && line[i + 1] && line[i] != '\n'; i += 2)
            s[n++] = (char)(Hex(line[i]) * 16 + Hex(line[i + 1]));
        s[n] = 0;
        double d = atof(s);
        float fa = (float)d;
        float f1 = -12345.0f, f2 = -12345.0f;
        int c1 = sscanf(s, "%f", &f1), c2 = sscanf(s, "%g", &f2);
        char* end = 0;
        strtod(s, &end);
        unsigned __int64 db;
        unsigned int fab, f1b, f2b;
        memcpy(&db, &d, 8);
        memcpy(&fab, &fa, 4);
        memcpy(&f1b, &f1, 4);
        memcpy(&f2b, &f2, 4);
        printf("%08x%08x %08x %d %08x %d %08x %d", (unsigned int)(db >> 32), (unsigned int)db, fab, c1, f1b, c2, f2b,
               (int)(end - s));
        // the game's own float formats on the whole field (sh3.exe menu layout, NavMap / Dials / ConfigureMan,
        // PageRecognitionManual / PageLoading, CampaignRadioMessages, PeriscopeView; SimData's storm "%f,%f")
        static const char* const fmts[5] = { "%g,%g,%g,%g", "%f,%f", "%f,%f,%f,%f", "%d %d %d %d %d %f %d",
                                             "%*[^(](%f,%f)(%f,%f)(%f,%f)" };
        for (int k = 0; k < 5; k++) {
            float v[6];
            int iv[6];
            for (int j = 0; j < 6; j++) {
                v[j] = -12345.0f;
                iv[j] = -12345;
            }
            int c;
            if (k == 3)
                c = sscanf(s, fmts[k], &iv[0], &iv[1], &iv[2], &iv[3], &iv[4], &v[0], &iv[5]);
            else
                c = sscanf(s, fmts[k], &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]);
            unsigned int h = 2166136261u;      // FNV-1a over the outputs
            for (int j = 0; j < 6; j++) {
                unsigned int b;
                memcpy(&b, &v[j], 4);
                h = (h ^ b) * 16777619u;
                h = (h ^ (unsigned int)iv[j]) * 16777619u;
            }
            printf(" %d:%08x", c, h);
        }
        printf("\n");
    }
    return 0;
}
