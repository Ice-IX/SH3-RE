/* ogg_hash.c: the driver of run_ogg_x64.py (stage 3c X3 round 3 / X4: D13 in Sound.act).  Built once per
 * architecture (VS2022 x86 and x64), it loads the ogg_dec.c DLL of the same architecture (libvorbis 1.3.7 /
 * libogg 1.3.6 as Sound.act links them) and decodes every file of a job list ("<sha256>\t<path>" lines) the way
 * COggFile does (ogg_dec.c's ogg_decode).  Per file one line:
 *   S\t<sha>                                                    before the decode (a crash names the file)
 *   R\t<sha>\t<open>,<ch>,<rate>,<total>,<bytes>,<stop>,<last>,<rewind>\t<FNV-1a 64 of the PCM, hex>
 *   E\t<sha>\t<why>                                             unreadable
 * run_ogg_x64.py compares the two architectures' lines: they must be equal. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int open_rc;
    int channels;
    long rate;
    double pcm_total;
    long bytes;
    int stop;
    long last;
    int rewind;
} dec_result;

typedef char *(*DecodeFn)(const char *data, int size, dec_result *r);
typedef void (*FreeFn)(void *p);

int main(int argc, char **argv)
{
    HMODULE m;
    DecodeFn dec;
    FreeFn fr;
    FILE *jobs;
    char line[4096];
    if (argc != 3) {
        fprintf(stderr, "usage: ogg_hash <jobs.txt> <ogg_dec.dll>\n");
        return 2;
    }
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    m = LoadLibraryA(argv[2]);
    if (!m) {
        fprintf(stderr, "ogg_hash: LoadLibrary %s failed (%lu)\n", argv[2], GetLastError());
        return 3;
    }
    dec = (DecodeFn)GetProcAddress(m, "ogg_decode");
    fr = (FreeFn)GetProcAddress(m, "ogg_free");
    if (!dec || !fr) {
        fprintf(stderr, "ogg_hash: no ogg_decode / ogg_free in %s\n", argv[2]);
        return 3;
    }
    jobs = fopen(argv[1], "r");
    if (!jobs) {
        fprintf(stderr, "ogg_hash: no %s\n", argv[1]);
        return 2;
    }
    while (fgets(line, sizeof line, jobs)) {
        char *tab = strchr(line, '\t'), *nl;
        FILE *f;
        long size;
        char *data, *pcm;
        dec_result r;
        unsigned __int64 h = 14695981039346656037ULL;
        long i;
        if (!tab)
            continue;
        *tab++ = 0;
        nl = strpbrk(tab, "\r\n");
        if (nl)
            *nl = 0;
        printf("S\t%s\n", line);
        fflush(stdout);
        f = fopen(tab, "rb");
        if (!f) {
            printf("E\t%s\topen failed\n", line);
            continue;
        }
        fseek(f, 0, SEEK_END);
        size = ftell(f);
        fseek(f, 0, SEEK_SET);
        data = (char *)malloc(size ? size : 1);
        if (!data || fread(data, 1, size, f) != (size_t)size) {
            fclose(f);
            free(data);
            printf("E\t%s\tread failed\n", line);
            continue;
        }
        fclose(f);
        pcm = dec(data, (int)size, &r);
        for (i = 0; pcm && i < r.bytes; i++) {
            h ^= (unsigned char)pcm[i];
            h *= 1099511628211ULL;
        }
        printf("R\t%s\t%d,%d,%ld,%.17g,%ld,%d,%ld,%d\t%016llx\n", line, r.open_rc, r.channels, r.rate, r.pcm_total,
               r.bytes, r.stop, r.last, r.rewind, h);
        fflush(stdout);
        if (pcm)
            fr(pcm);
        free(data);
    }
    fclose(jobs);
    return 0;
}
