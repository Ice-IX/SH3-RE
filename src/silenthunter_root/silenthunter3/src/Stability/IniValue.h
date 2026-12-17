// IniValue.h -- the value rules of the communitypatches.ini keys that are read outside the community-patch loader
// ([Stability], [Debug]): Stability.cpp, StateDump.cpp, MessageNet's MsgLog.h, SimData's SimIdLog.h, Kernel's
// RandLog.cpp, vs/shared/ftol_compat.cpp.  No CRT call and no other include, so a DLL's early reader (DllMain, before
// sh3.exe's C runtime is initialised) and every image of the VS2022 build can use it.
//
// The rules are communitypatches.ini.md section 1 (as CommunityPatches.cpp's ParseBool / ParseUnsigned): blanks
// around the value and an inline "; comment" are ignored (GetPrivateProfileString keeps the comment); a malformed
// value keeps the default (TEST_DECISIONS.md items 1 and 3, 2026-12-16).
#ifndef STABILITY_INIVALUE_H
#define STABILITY_INIVALUE_H

static inline int StabIEq(const char *a, const char *b)       // ASCII case-insensitive equality (no CRT call)
{
    for (;; a++, b++) {
        char x = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a, y = *b >= 'A' && *b <= 'Z' ? *b + 32 : *b;
        if (x != y)
            return 0;
        if (!x)
            return 1;
    }
}

static inline int StabIniBlank(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

// The value's one word: leading blanks skipped, copied into w (at most n - 1 characters); 1 when nothing but blanks
// or a "; comment" follows it, 0 when the value has a second word or a longer word (w then does not count).
static inline int StabIniWord(const char *v, char *w, unsigned int n)
{
    while (StabIniBlank(*v))
        v++;
    unsigned int i = 0;
    for (; i + 1 < n && v[i] && !StabIniBlank(v[i]) && v[i] != ';'; i++)
        w[i] = v[i];
    w[i] = 0;
    for (v += i; StabIniBlank(*v); v++)
        ;
    return !*v || *v == ';';
}

// An ini value as a switch: 1 for "1", "on", "true", "yes", 0 for "0", "off", "false", "no" (any case); missing,
// empty or any other value ("zzz", "2", "00", "1 2") = def.  (Until 2026-12-16 any value but these offs was on:
// A2-CPK-13; TEST_DECISIONS.md item 1.)
static inline int StabSwitchValue(const char *v, int def)
{
    char w[8];
    if (!v || !StabIniWord(v, w, sizeof(w)) || !w[0])
        return def != 0;
    if (StabIEq(w, "1") || StabIEq(w, "on") || StabIEq(w, "true") || StabIEq(w, "yes"))
        return 1;
    if (StabIEq(w, "0") || StabIEq(w, "off") || StabIEq(w, "false") || StabIEq(w, "no"))
        return 0;
    return def != 0;
}

// An ini value as an unsigned 32-bit number: decimal digits, or "0x" and hex digits (a leading 0 is decimal).  1 and
// *out set when the value is such a number; 0 and *out unchanged for anything else: missing, empty, a sign, "1.5",
// "10abc", "1 2", more than 32 bits (TEST_DECISIONS.md items 3 and 4: the caller keeps its default).
static inline int StabUIntValue(const char *v, unsigned int *out)
{
    char w[24];
    if (!v || !StabIniWord(v, w, sizeof(w)) || !w[0])
        return 0;
    const char *s = w;
    unsigned int base = 10, r = 0;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        base = 16;
        s += 2;
    }
    if (!*s)
        return 0;
    for (; *s; s++) {
        unsigned int d;
        char c = *s >= 'A' && *s <= 'Z' ? *s + 32 : *s;
        if (c >= '0' && c <= '9')
            d = c - '0';
        else if (base == 16 && c >= 'a' && c <= 'f')
            d = c - 'a' + 10;
        else
            return 0;
        if (r > (0xffffffffu - d) / base)
            return 0;
        r = r * base + d;
    }
    *out = r;
    return 1;
}

#endif
