// GSIniFile.cpp - the game-service SDK's configuration file helpers (Multiplayer.act, from 0x10010350, the
// object after GSConfig.cpp; the reader class itself, ctor 0x10012230, is not written).  No __FILE__: the
// file name and every name are FITTED.  /GS project (none of these has a buffer), no /EHsc.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "GSSdk.h"

// A bounded copy: false when the source was truncated.
// FUNCTION: MULTIPLAYER 0x10010350
bool GSCopyString(char *dst, const char *src, int size)
{
    strncpy(dst, src, size);
    if (dst[size - 1]) {
        dst[size - 1] = 0;
        return false;
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x10010390
void GSFatal(const char *text)
{
    puts(text);
    abort();
}

// "[name]" after leading blanks: the section name.
// FUNCTION: MULTIPLAYER 0x100103b0
// (logic and block order as the original; the original keeps the line in esi, the index in eax and the
// count in edx, this source the line in edx and the count in edi: five declaration/type forms tried)
bool __stdcall GSParseSection(const char *line, char *name)
{
    int i = 0;
    int n = 0;
    char c;
    while ((c = line[i]) == '\t' || c == ' ')
        i++;
    if (c == '[') {
        i++;
        for (const char *p = line + i; *p; p++) {
            if (*p == ']') {
                name[n] = 0;
                return true;
            }
            name[n++] = *p;
        }
        name[0] = 0;
    }
    return false;
}
