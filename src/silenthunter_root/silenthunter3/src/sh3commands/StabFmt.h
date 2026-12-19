// StabFmt.h -- stage-2 fix UI-12 (docs/stability/STABILITY_FIXES.md): a check of a localised menu string used as
// a printf format.  Included only by STAB_ENABLED builds (the Stability guard blocks of SubCmd.cpp and the other
// users); the reference build never sees it.
//
// StabFmtOk(fmt, kinds, size, slen) is true when sprintf(buf[size], fmt, args...) is safe: fmt is not NULL, its
// conversions can take the arguments the call passes (kinds: 'd' an int, 'f' a double of int range, 's' a string
// of at most slen characters), read as printf reads them, by 4-byte stack slots: an integer conversion may take
// any slot (a mismatch prints a wrong number, as the original does), a floating one must start on an 'f'
// argument and a %s must take an 's' argument (otherwise it would dereference a number), and the longest possible
// output fits in size bytes.  When it is false the caller uses the plain text instead (StabFmtPlain).  Every stock
// string passes, so stock output is unchanged.  sh3.exe imports no _snprintf / _vsnprintf, hence a check instead
// of a bounded format.
#ifndef STABFMT_H
#define STABFMT_H

// The variadic slots of a double: two 4-byte stack slots on x86, one 8-byte slot on x64 (every variadic
// argument takes one; without this the model's slots ran ahead of printf's after a double, x64 audit DECL-1)
#ifdef _WIN64
#define STABFMT_DSLOTS 1
#else
#define STABFMT_DSLOTS 2
#endif

// StabFmtNeed: the longest output the call can produce, with its terminator (0: not safe at any size)
static unsigned int StabFmtNeed(const char *f, const char *kinds, unsigned int slen)
{
    if (!f)
        return 0;
    char slots[64];                 // the argument slots: 'i' an int, 'F' + 'f' a double, 'S' a string (A2-B-01: 64, the career summary passes 33 arguments)
    unsigned int ns = 0, cur = 0, total = 0;
    for (; *kinds && ns < 62; kinds++) {
        if (*kinds == 'f') {
            slots[ns++] = 'F';
            if (STABFMT_DSLOTS == 2)
                slots[ns++] = 'f';
        } else
            slots[ns++] = *kinds == 's' ? 'S' : 'i';
    }
    while (*f) {
        if (*f++ != '%') {
            total++;
            continue;
        }
        if (*f == '%') {
            f++;
            total++;
            continue;
        }
        while (*f == '-' || *f == '+' || *f == ' ' || *f == '#' || *f == '0')
            f++;
        unsigned int width = 0, prec = 0;
        bool hasPrec = false;
        if (*f == '*')
            return 0;
        while (*f >= '0' && *f <= '9') {
            width = width * 10 + (*f++ - '0');
            if (width > 1000)
                return 0;
        }
        if (*f == '.') {
            f++;
            hasPrec = true;
            if (*f == '*')
                return 0;
            while (*f >= '0' && *f <= '9') {
                prec = prec * 10 + (*f++ - '0');
                if (prec > 1000)
                    return 0;
            }
        }
        bool wide = false;
#if _MSC_VER >= 1900
        // VS2022 (UCRT; measured with the pinned toolset, docs/modernization/STAGE3A_WORKPLAN.md WP6): one length
        // modifier of hh, h, l, ll, L, j, z, t, w, I, I32, I64, T.  A repeated or mixed one (%lld is ll; %hhhd, %hld),
        // N, L / w with an integer and %n call the invalid parameter handler (the process ends) where MSVCR71
        // printed something; F is a conversion (the uppercase %f), so are a / A (hex float).  An unknown conversion
        // character is printed as it is, as by MSVCR71.  hh, h, z, t, I, I32 take one int slot (a %s stays narrow),
        // l / w make %s / %c wide, ll, j, I64, L, T take other slots or are refused here
        bool wideW = false;
        if (f[0] == 'h' && f[1] == 'h')
            f += 2;
        else if (f[0] == 'I' && f[1] == '3' && f[2] == '2')
            f += 3;
        else if ((f[0] == 'l' && f[1] == 'l') || (f[0] == 'I' && f[1] == '6' && f[2] == '4'))
            return 0;           // 8 bytes: other slots
        else if (*f == 'l' || *f == 'w') {
            wideW = *f == 'w';
            f++;
            wide = true;
        } else if (*f == 'h' || *f == 'z' || *f == 't' || *f == 'I')
            f++;
        if (*f == 'h' || *f == 'l' || *f == 'L' || *f == 'j' || *f == 'z' || *f == 't' || *f == 'w' || *f == 'I' ||
            *f == 'T' || *f == 'N')
            return 0;           // a second modifier, I64, or one this model does not take
        if (*f == 'F' || *f == 'a' || *f == 'A') {      // %F: as %f; %a / %A: at most "-0x1.<prec>p+1023"
            char c = *f++;
            if (cur >= ns || slots[cur] != 'F')
                return 0;
            unsigned int n = c == 'F' ? 13 + (hasPrec ? prec : 6) : 12 + (hasPrec ? prec : 13);
            cur += STABFMT_DSLOTS;
            total += width > n ? width : n;
            continue;
        }
        if (wideW && *f != 's' && *f != 'c')
            return 0;           // %wd ...: invalid in UCRT
#else
        // A2-EXE-12: the VC7.1 CRT's size prefixes are h, l, L, N, F, w (output.c CH_SIZE), and they may repeat
        // (%lld, %hhs: the state stays ST_SIZE); h, N, F change nothing for these conversions, l and w make
        // %s / %c wide, L / I take other slots
        for (;;) {
            if (*f == 'h' || *f == 'N' || *f == 'F')
                f++;
            else if (*f == 'l' || *f == 'w') {
                f++;
                wide = true;
            } else if (*f == 'L' || *f == 'I')
                return 0;           // (a long double / __int64 takes other slots)
            else
                break;
        }
#endif
        char c = *f;
        if (!c)
            break;
        f++;
        unsigned int n;
        switch (c) {
        case 'd': case 'i': case 'u': case 'x': case 'X': case 'o':
            n = 12;
            if (hasPrec && prec + 1 > n)
                n = prec + 1;
            cur++;                  // any slot (past the arguments: a garbage number, as the original)
            break;
        case 'c':
            n = 1;
            cur++;
            break;
        case 'f': case 'e': case 'E': case 'g': case 'G':
            if (cur >= ns || slots[cur] != 'F')
                return 0;
            n = (c == 'f' ? 13 : 20) + (hasPrec ? prec : 6);
            cur += STABFMT_DSLOTS;
            break;
        case 's':
            if (wide || cur >= ns || slots[cur] != 'S')
                return 0;
            n = hasPrec && prec < slen ? prec : slen;
            cur++;
            break;
        case 'n': case 'p': case 'S': case 'C': case 'Z':
            return 0;
        default:                    // not a conversion: printed as it is, no argument taken
            total += width > 1 ? width : 1;
            continue;
        }
        total += width > n ? width : n;
    }
    return total + 1;
}

static bool StabFmtOk(const char *f, const char *kinds, unsigned int size, unsigned int slen)
{
    unsigned int n = StabFmtNeed(f, kinds, slen);
    return n && n <= size;
}

// the fallback: the format's own text (or "" for NULL), cut to the buffer
static char *StabFmtPlain(char *d, const char *f, unsigned int size)
{
    if (!f)
        f = "";
    unsigned int i = 0;
    for (; i + 1 < size && f[i]; i++)
        d[i] = f[i];
    d[i] = 0;
    return d;
}

// UI-12 (round 2): the check and the call in one.  StabFmt(d, size, f, kinds, slen, args...) is sprintf(d, f,
// args...) when StabFmtOk(f, kinds, size, slen), else StabFmtPlain(d, f, size).  The arguments must be exactly
// the kinds named, in order ('d' int, 'f' double, 's' char*); slen bounds every string argument (StabSLen).
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
static char *StabFmt(char *d, unsigned int size, const char *f, const char *kinds, unsigned int slen, ...)
{
    if (StabFmtOk(f, kinds, size, slen)) {
        va_list ap;
        va_start(ap, slen);
        vsprintf(d, f, ap);
        va_end(ap);
    } else
        StabFmtPlain(d, f, size);
    return d;
}

// UI-12 (round 3): StabFmtCut(d, size, f, kinds, slen, args...) is StabFmt with a cut instead of the plain text
// when only the size is short: a format the arguments fit is printed (into a heap buffer of the longest possible
// output when d[size] may be too small) and cut to d[size].  So the output is the original's whenever the
// original did not overflow (the bound is a worst case: %d counts 12 characters, every %s the longest string),
// a cut otherwise; a NULL format or a mismatched specifier gives the plain text.  A double need not be of int
// range here: each 'f' argument adds the 310 digits a %f of DBL_MAX can print to the bound.
static char *StabFmtCut(char *d, unsigned int size, const char *f, const char *kinds, unsigned int slen, ...)
{
    if (!size)
        return d;
    unsigned int n = StabFmtNeed(f, kinds, slen);
    if (n)
        for (const char *k = kinds; *k; k++)
            if (*k == 'f')
                n += 310;
    va_list ap;
    va_start(ap, slen);
    if (!n)
        StabFmtPlain(d, f, size);
    else if (n <= size)
        vsprintf(d, f, ap);
    else {
        char stack[512];            // A2-EXE-09: no heap allocation when the bound fits (a per-frame call in port)
        char *t = n <= sizeof stack ? stack : new char[n];
        vsprintf(t, f, ap);
        unsigned int i = 0;
        for (; i + 1 < size && t[i]; i++)
            d[i] = t[i];
        d[i] = 0;
        if (t != stack)
            delete[] t;
    }
    va_end(ap);
    return d;
}

// the longest of up to four string arguments (NULL prints as "(null)")
static unsigned int StabSLen(const char *a, const char *b = 0, const char *c = 0, const char *e = 0)
{
    const char *s[4] = { a, b, c, e };
    unsigned int m = 0;
    for (int i = 0; i < 4; i++) {
        unsigned int n = s[i] ? (unsigned int)strlen(s[i]) : 6;
        if (n > m)
            m = n;
    }
    return m;
}

// strcat(t, sep); strcat(t, line) cut so that t[size] does not overflow (sep: "" or "\n")
static void StabCat(char *t, unsigned int size, const char *sep, const char *line)
{
    unsigned int n = (unsigned int)strlen(t);
    const char *parts[2] = { sep, line };
    for (int k = 0; k < 2; k++)
        for (const char *p = parts[k]; *p && n + 1 < size; p++)
            t[n++] = *p;
    t[n] = 0;
}

#endif  // STABFMT_H
