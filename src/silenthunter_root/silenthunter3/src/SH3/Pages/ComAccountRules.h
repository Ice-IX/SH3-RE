// ComAccountRules.h -- the Ubi.com account form's three checks of CPageComMain::Validate (PageComMain.cpp), written
// out by hand for the VS2022 build: ATL 14 has no <atlrx.h> (removed after VS2005; STAGE3A_WORKPLAN decision 7).
// The VC7.1 build keeps the original CAtlRegExp patterns.  Each function accepts exactly the strings the ATL 7.1
// pattern accepts (case-sensitive Parse, Match on the whole input):
//
//   name      ^{[a-zA-Z][a-zA-Z0-9_\.\-][a-zA-Z0-9_\.\-]+}$
//             a letter, then two or more of letters, digits, '_', '.', '-'
//   password  ^{[_\.\-]*(([0-9][0-9_\.\-]*[a-zA-Z])|([a-zA-Z][a-zA-Z_\.\-]*[0-9]))[a-zA-Z0-9_\.\-]*}$
//             only letters, digits, '_', '.', '-', with at least one letter and one digit
//   e-mail    ^{[a-zA-Z0-9]+([a-zA-Z0-9_\.\-]+)*}@{[a-zA-Z0-9]+((\.|-)[a-zA-Z0-9]+)*}\.{[a-zA-Z0-9]+}$
//             local part: a letter or digit, then letters, digits, '_', '.', '-'; one '@'; then runs of letters /
//             digits separated by single '.' or '-', at least two runs, the last separator a '.'
//
// The checks are differential-tested against the real atlrx.h compiled by VC7.1 (src/tests/SH3/run_com_rules.py):
// equal on every sample.  Only bytes 0x01..0x7f were compared: for a byte >= 0x80 ATL 7.1 indexes its 32-byte range
// bit field with a sign-extended char (atlrx.h RE_RANGE, `size_t u = (size_t) *sz`), i.e. reads about 512 MB past it
// (an access violation or a random answer); here such a byte is simply not in any set (rejected).
// Header-only, no includes: it compiles under both toolchains (the VC7.1 test builds it too).
#ifndef SH3_COMACCOUNTRULES_H
#define SH3_COMACCOUNTRULES_H

inline bool ComRuleIsLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
inline bool ComRuleIsDigit(char c) { return c >= '0' && c <= '9'; }
inline bool ComRuleIsAlnum(char c) { return ComRuleIsLetter(c) || ComRuleIsDigit(c); }
inline bool ComRuleIsWord(char c) { return ComRuleIsAlnum(c) || c == '_' || c == '.' || c == '-'; }   // [a-zA-Z0-9_\.\-]

// ^{[a-zA-Z][a-zA-Z0-9_\.\-][a-zA-Z0-9_\.\-]+}$
inline bool ComNameRule(const char* s)
{
    if (!ComRuleIsLetter(s[0]))
        return false;
    int n = 1;
    for (; s[n]; n++)
        if (!ComRuleIsWord(s[n]))
            return false;
    return n >= 3;
}

// ^{[_\.\-]*(([0-9][0-9_\.\-]*[a-zA-Z])|([a-zA-Z][a-zA-Z_\.\-]*[0-9]))[a-zA-Z0-9_\.\-]*}$
inline bool ComPasswordRule(const char* s)
{
    bool letter = false, digit = false;
    for (; *s; s++) {
        if (!ComRuleIsWord(*s))
            return false;
        letter = letter || ComRuleIsLetter(*s);
        digit = digit || ComRuleIsDigit(*s);
    }
    return letter && digit;
}

// ^{[a-zA-Z0-9]+([a-zA-Z0-9_\.\-]+)*}@{[a-zA-Z0-9]+((\.|-)[a-zA-Z0-9]+)*}\.{[a-zA-Z0-9]+}$
inline bool ComEmailRule(const char* s)
{
    if (!ComRuleIsAlnum(*s))
        return false;
    for (s++; ComRuleIsWord(*s); s++)
        ;
    if (*s++ != '@')
        return false;
    int runs = 0;
    char lastSep = 0;
    for (;;) {
        if (!ComRuleIsAlnum(*s))      // a run of letters / digits must follow '@' and every separator
            return false;
        while (ComRuleIsAlnum(*s))
            s++;
        runs++;
        if (*s == 0)
            return runs >= 2 && lastSep == '.';
        if (*s != '.' && *s != '-')
            return false;
        lastSep = *s++;
    }
}

#endif
