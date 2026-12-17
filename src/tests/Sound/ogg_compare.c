/* ogg_compare.c: the driver of run_ogg_compare.py.  Loads the decoder DLLs (ogg_dec.c; the first is the reference,
 * libvorbis 1.0 as 1.4b), decodes every file of a job list with each and prints one line a file:
 *
 *   R <tab> id <tab> size <tab> per DLL: open_rc,channels,rate,pcm_total,bytes,stop,last,rewind
 *     <tab> per DLL after the first, against the first: compared samples,differing samples,max diff,sum of squares,
 *           the peak (absolute) of the samples the longer of the two has past the other's end
 *
 * Usage: ogg_compare.exe JOBS DLL [DLL ...]    JOBS: lines <id> <tab> <path>.  A line "S <tab> id" is printed
 * before a file is decoded, so the caller can name the file a crash or a hang happened on. */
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

typedef char *(*decode_fn)(const char *data, int size, dec_result *r);
typedef void (*free_fn)(void *p);

#define MAX_DLLS 4

int main(int argc, char **argv)
{
    decode_fn dec[MAX_DLLS];
    free_fn fre[MAX_DLLS];
    int ndll = argc - 2, i;
    FILE *j;
    char line[4096];
    if (argc < 3 || ndll > MAX_DLLS) {
        printf("usage: ogg_compare JOBS DLL [DLL ...]\n");
        return 2;
    }
    for (i = 0; i < ndll; i++) {
        HMODULE h = LoadLibraryA(argv[2 + i]);
        if (!h) {
            printf("cannot load %s (%lu)\n", argv[2 + i], GetLastError());
            return 2;
        }
        dec[i] = (decode_fn)GetProcAddress(h, "ogg_decode");
        fre[i] = (free_fn)GetProcAddress(h, "ogg_free");
        if (!dec[i] || !fre[i]) {
            printf("%s: no ogg_decode / ogg_free\n", argv[2 + i]);
            return 2;
        }
    }
    j = fopen(argv[1], "r");
    if (!j) {
        printf("cannot open %s\n", argv[1]);
        return 2;
    }
    while (fgets(line, sizeof(line), j)) {
        char *tab = strchr(line, '\t'), *path, *data;
        dec_result r[MAX_DLLS];
        char *pcm[MAX_DLLS];
        FILE *f;
        long size;
        if (!tab)
            continue;
        *tab = 0;
        path = tab + 1;
        path[strcspn(path, "\r\n")] = 0;
        printf("S\t%s\n", line);
        fflush(stdout);
        f = fopen(path, "rb");
        if (!f) {
            printf("E\t%s\tcannot open\n", line);
            continue;
        }
        fseek(f, 0, SEEK_END);
        size = ftell(f);
        fseek(f, 0, SEEK_SET);
        data = (char *)malloc(size ? size : 1);
        if (fread(data, 1, size, f) != (size_t)size) {
            fclose(f);
            free(data);
            printf("E\t%s\tcannot read\n", line);
            continue;
        }
        fclose(f);
        printf("R\t%s\t%ld", line, size);
        for (i = 0; i < ndll; i++) {
            pcm[i] = dec[i](data, (int)size, &r[i]);
            printf("\t%d,%d,%ld,%.0f,%ld,%d,%ld,%d", r[i].open_rc, r[i].channels, r[i].rate, r[i].pcm_total,
                   r[i].bytes, r[i].stop, r[i].last, r[i].rewind);
        }
        for (i = 1; i < ndll; i++) {
            long n = (r[0].bytes < r[i].bytes ? r[0].bytes : r[i].bytes) / 2, k, ndiff = 0, maxd = 0;
            double sq = 0;
            const short *a = (const short *)pcm[0], *b = (const short *)pcm[i];
            const short *lng = r[0].bytes > r[i].bytes ? a : b;
            long nl = (r[0].bytes > r[i].bytes ? r[0].bytes : r[i].bytes) / 2, tail = 0;
            if (!a || !b)
                n = 0;
            for (k = n; lng && k < nl; k++) {
                long v = lng[k] < 0 ? -(long)lng[k] : lng[k];
                if (v > tail)
                    tail = v;
            }
            for (k = 0; k < n; k++) {
                long d = (long)a[k] - (long)b[k];
                if (d) {
                    if (d < 0)
                        d = -d;
                    ndiff++;
                    if (d > maxd)
                        maxd = d;
                    sq += (double)d * d;
                }
            }
            printf("\t%ld,%ld,%ld,%.0f,%ld", n, ndiff, maxd, sq, tail);
        }
        printf("\n");
        fflush(stdout);
        for (i = 0; i < ndll; i++)
            if (pcm[i])
                fre[i](pcm[i]);
        free(data);
    }
    fclose(j);
    printf("DONE\n");
    return 0;
}
