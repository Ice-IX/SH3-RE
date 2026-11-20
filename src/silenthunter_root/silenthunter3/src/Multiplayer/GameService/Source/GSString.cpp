// GSString.cpp - the game-service library's string helpers (Multiplayer.act, 0x10041be0-0x10041d66, the object
// after GSItem.cpp).  0x10041cf0 and 0x10041d60 are wrappers that compile to a bare `jmp [__imp_strncmp]` /
// `jmp [__imp_vsprintf]`; they are not import thunks (MSVCR71's thunks are linked after the game libraries,
// 0x100461e6-), so GSTrace.cpp's and GameServer.cpp's plain `vsprintf` calls (FITTED) reach GSVsprintf.  No
// __FILE__: the file name and every name are FITTED (GSItem.h).  No /GS (docs/multiplayer.md).
#include <stdio.h>
#include <string.h>
#include "GSItem.h"

// FUNCTION: MULTIPLAYER 0x10041be0
void GSClearString(char *s)
{
    s[0] = 0;
}

// FUNCTION: MULTIPLAYER 0x10041bf0
void GSStrCpy(char *dst, const char *src)
{
    strcpy(dst, src);
}

// FUNCTION: MULTIPLAYER 0x10041c10
void CopyName(char *dst, const char *src, int size)
{
    if (size < 1)
        return;
    strncpy(dst, src, size - 1);
    dst[size - 1] = 0;
}

// FUNCTION: MULTIPLAYER 0x10041c40
void GSStrNCopyZ(char *dst, const char *src, int size)
{
    if (size < 1)
        return;
    memset(dst, 0, size);
    strncpy(dst, src, size - 1);
}

// FUNCTION: MULTIPLAYER 0x10041c80
int GSStrLen(const char *s)
{
    return strlen(s);
}

// FUNCTION: MULTIPLAYER 0x10041ca0
int GSStrCmp(const char *a, const char *b)
{
    return strcmp(a, b);
}

// FUNCTION: MULTIPLAYER 0x10041cf0
int GSStrNCmp(const char *a, const char *b, int n)
{
    return strncmp(a, b, n);
}

// FUNCTION: MULTIPLAYER 0x10041d00
void GSStrCat(char *dst, const char *src)
{
    strcat(dst, src);
}

// FUNCTION: MULTIPLAYER 0x10041d40
int GSSprintf(char *dst, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    return vsprintf(dst, fmt, args);
}

// FUNCTION: MULTIPLAYER 0x10041d60
int GSVsprintf(char *dst, const char *fmt, va_list args)
{
    return vsprintf(dst, fmt, args);
}
