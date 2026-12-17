// StabLog.h -- [Stability] CheckBrokenFiles (BROKEN-FILES, docs/stability/GAMEPLAY_FIXES.md): the line a reader
// writes when it finds a broken file (a cut crew file, a cut or garbled .mis, a replay whose last chunk is cut, a
// save date out of range, an invalid gameplay setting).  Appended to SH3Stability.log in the current folder, which
// is the game folder (the game opens all its data files relative to it).  Only a broken file writes, so a normal
// session leaves no file.  At most 100 lines per source file and run; a log over 1 MB is started anew.
//
// Line: "<date> <time> BROKEN-FILES: <file>: <problem>; <what the game does instead>"
//
// Header-only and C runtime only (fopen / fputs / fclose / time / localtime / strftime / _vsnprintf), so it adds no
// imported DLL to any image (re/tools/check_dll.py).  The caller tests STAB_FIX(CheckBrokenFiles) first.
#ifndef STABLOG_H
#define STABLOG_H

#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>

#define STAB_LOG_NAME       "SH3Stability.log"

static int s_stabLogLines = 0;

static void StabBrokenFileLog(const char *file, const char *fmt, ...)
{
    if (s_stabLogLines >= 100)
        return;
    char text[600];
    va_list a;
    va_start(a, fmt);
    _vsnprintf(text, sizeof(text) - 1, fmt, a);
    va_end(a);
    text[sizeof(text) - 1] = 0;
    char stamp[32];
    stamp[0] = 0;
    time_t t = time(0);
    struct tm *lt = localtime(&t);
    if (lt)
        strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", lt);
    FILE *f = fopen(STAB_LOG_NAME, "ab");
    if (!f)
        return;
    if (s_stabLogLines == 0 && fseek(f, 0, SEEK_END) == 0 && ftell(f) > 0x100000) {
        fclose(f);
        f = fopen(STAB_LOG_NAME, "wb");     // over 1 MB: started anew
        if (!f)
            return;
    }
    s_stabLogLines++;
    char line[800];
    _snprintf(line, sizeof(line) - 3, "%s BROKEN-FILES: %s: %s", stamp, file ? file : "(no name)", text);
    line[sizeof(line) - 3] = 0;
    size_t n = strlen(line);
    line[n] = '\r';
    line[n + 1] = '\n';
    line[n + 2] = 0;
    fputs(line, f);
    fclose(f);
}

#endif  // STABLOG_H
