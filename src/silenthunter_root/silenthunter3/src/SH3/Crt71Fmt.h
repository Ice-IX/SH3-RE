// Crt71Fmt.h -- MSVCR71's "%.<prec>f" for the VS2022 build (stage 3a WP6), where float text is data (a save, an ini
// written back): the UCRT prints the exact decimal value of a double, rounded half to even; MSVCR71 printed the
// value rounded to 17 significant digits, then rounded that text half away from zero, and printed -0.0 without its
// sign.  Crt71FormatFixed reproduces that (finite values; infinities and NaN in MSVCR71's 1.#INF / 1.#QNAN / 1.#IND
// spelling): checked against msvcr71.dll's sprintf on 1.2 million values by src/tests/SH3/run_crt_parse.py --print.
// Header-only; included only under _MSC_VER >= 1900 (the VC7.1 build keeps its CRT's printf).
#ifndef SH3_CRT71FMT_H
#define SH3_CRT71FMT_H
#include <stdio.h>
#include <string.h>

// out: at least 330 + prec bytes; returns out
inline char* Crt71FormatFixed(char* out, double v, int prec)
{
    unsigned char raw[8];
    memcpy(raw, &v, 8);
    bool neg = (raw[7] & 0x80) != 0;
    int bexp = ((raw[7] & 0x7f) << 4) | (raw[6] >> 4);
    if (bexp == 0x7ff) {                    // MSVCR71 (cfout / _cftof): the text "1.#INF", "1.#QNAN", "1.#IND" + zeros,
        bool mant = (raw[6] & 0x0f) || raw[5] || raw[4] || raw[3] || raw[2] || raw[1] || raw[0];   // rounded as digits
        const char* t = !mant ? "1#INF" : (neg && (raw[6] & 0x0f) == 0x08 && !raw[5] && !raw[4] && !raw[3] && !raw[2] &&
                                           !raw[1] && !raw[0]) ? "1#IND" : (raw[6] & 0x08) ? "1#QNAN" : "1#SNAN";
        char dig[400];                      // the "digits" 1, #, I, N, F, ... then '0's; '#' sits where the point goes
        int n = (int)strlen(t);
        memcpy(dig, t, n);
        while (n < prec + 2)
            dig[n++] = '0';
        dig[n] = 0;
        // dig[1 .. prec] are kept after "1."; MSVCR71 rounds its "digits" text at dig[prec + 1] ("1.#INF" %.2f: "1.#J")
        if (prec + 1 < n && dig[prec + 1] >= '5') {
            int i = prec;
            while (i > 0 && dig[i] == '9') {
                dig[i] = '0';
                i--;
            }
            dig[i]++;
        }
        char* o = out;
        if (neg)
            *o++ = '-';
        *o++ = dig[0];
        if (prec > 0) {
            *o++ = '.';
            for (int i = 1; i <= prec; i++)
                *o++ = dig[i];
        }
        *o = 0;
        return out;
    }
    // 17 significant digits as MSVCR71 forms them: rounded to nearest, an exact tie (the 18th digit 5 and nothing
    // after it) rounded down.  The UCRT's %e prints the exact decimal digits (70 are enough to see a tie)
    char e[100];
    sprintf(e, "%.70e", neg ? -v : v);      // d.ddd...e[+-]xxx
    char dig[18];
    dig[0] = e[0];
    memcpy(dig + 1, e + 2, 16);
    dig[17] = 0;
    int exp10 = 0;
    {
        const char* p = strchr(e, 'e') + 1;
        bool eneg = *p == '-';
        p++;
        while (*p)
            exp10 = exp10 * 10 + (*p++ - '0');
        if (eneg)
            exp10 = -exp10;
        const char* r = e + 18;             // the digits after the 17th
        bool above = false;
        if (*r > '5')
            above = true;
        else if (*r == '5')
            for (const char* q = r + 1; *q >= '0' && *q <= '9'; q++)
                if (*q != '0') {
                    above = true;
                    break;
                }
        if (above) {                        // round the 17 digits up
            int i = 16;
            while (i >= 0 && dig[i] == '9') {
                dig[i] = '0';
                i--;
            }
            if (i >= 0)
                dig[i]++;
            else {                          // 99999999999999999.5 -> 1e(exp10 + 1)
                dig[0] = '1';
                exp10++;
            }
        }
    }
    if (v == 0.0)
        exp10 = 0;
    // the decimal digits as an integer part and prec fraction digits: position of digit k is 10^(exp10 - k)
    // build the digit string from 10^max(exp10, 0) down to 10^-prec, rounding half away at 10^-prec
    int hi = exp10 > 0 ? exp10 : 0;
    int len = hi + 1 + prec;                // digits from 10^hi .. 10^-prec
    char buf[400];
    for (int i = 0; i < len; i++) {
        int k = exp10 - (hi - i);           // index into dig of the digit at 10^(hi - i)
        buf[i] = (k >= 0 && k < 17) ? dig[k] : '0';
    }
    int next = exp10 - (hi - len);          // the digit at 10^-(prec+1)
    bool up = next >= 0 && next < 17 && dig[next] >= '5';
    int lead = 0;
    if (up) {
        int i = len - 1;
        while (i >= 0 && buf[i] == '9') {
            buf[i] = '0';
            i--;
        }
        if (i >= 0)
            buf[i]++;
        else
            lead = 1;                       // 9.99 -> 10.0
    }
    char* o = out;
    if (neg && !(v == 0.0))                 // -0.0 prints without its sign; a negative value that rounds to 0 keeps it
        *o++ = '-';
    if (lead)
        *o++ = '1';
    for (int i = 0; i <= hi; i++)
        *o++ = buf[i];
    if (prec > 0) {
        *o++ = '.';
        for (int i = hi + 1; i < len; i++)
            *o++ = buf[i];
    }
    *o = 0;
    return out;
}

#endif
