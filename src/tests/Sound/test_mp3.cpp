// test_mp3.cpp: decodes MP3 files with OUR CMp3File (Sound/SoundFile.cpp + Mp3Stream.cpp + DrMp3.cpp) the way
// CSSource streams one (CMp3File(2), SetBuffer(bytes per second), Read of that many bytes until a short read) and
// writes the 16-bit PCM.  Built and run by run_mp3_compare.py (VC7.1 and VS2022).
//
// Usage: test_mp3.exe JOBS   (or the environment variable SH3_MP3_JOBS = JOBS)
// JOBS: a text file, one job a line: <input mp3> TAB <output pcm>.  Per job one line on stdout:
//   RESULT <tab> input <tab> open | noopen <tab> channels <tab> rate <tab> bytes <tab> reads
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "SoundReaders.h"

static int Decode(char *in, const char *out)
{
    CMp3File *f = new CMp3File(2);
    if (!f->Open(in)) {
        printf("RESULT\t%s\tnoopen\t0\t0\t0\t0\n", in);
        delete f;
        return 0;
    }
    unsigned int half = f->m_nAvgBytesPerSec;
    if (half == 0 || half > 0x100000) {
        printf("RESULT\t%s\tbadformat\t%d\t%u\t0\t0\n", in, f->m_nChannels, f->m_nSamplesPerSec);
        delete f;
        return 1;
    }
    f->SetBuffer(half);
    char *buf = (char *)malloc(half);
    FILE *o = fopen(out, "wb");
    unsigned int total = 0, reads = 0;
    for (;;) {
        int got = f->Read(buf, half);
        reads++;
        if (got < 0 || (unsigned int)got > half) {
            printf("RESULT\t%s\tbadread\t%d\t%u\t%u\t%u\n", in, f->m_nChannels, f->m_nSamplesPerSec, total, reads);
            return 1;
        }
        if (o)
            fwrite(buf, 1, got, o);
        total += got;
        if ((unsigned int)got < half || reads > 100000)
            break;
    }
    if (o)
        fclose(o);
    printf("RESULT\t%s\topen\t%d\t%u\t%u\t%u\n", in, f->m_nChannels, f->m_nSamplesPerSec, total, reads);
    free(buf);
    delete f;
    return 0;
}

int main(int argc, char **argv)
{
    const char *jobs = argc > 1 ? argv[1] : getenv("SH3_MP3_JOBS");
    if (!jobs) {
        printf("no job list\n");
        return 2;
    }
    FILE *j = fopen(jobs, "r");
    if (!j) {
        printf("cannot open %s\n", jobs);
        return 2;
    }
    char line[2048];
    int bad = 0;
    while (fgets(line, sizeof(line), j)) {
        char *tab = strchr(line, '\t');
        if (!tab)
            continue;
        *tab = 0;
        char *out = tab + 1;
        out[strcspn(out, "\r\n")] = 0;
        bad |= Decode(line, out);
        fflush(stdout);
    }
    fclose(j);
    return bad;
}
