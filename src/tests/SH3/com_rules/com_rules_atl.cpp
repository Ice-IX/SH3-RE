// com_rules_atl.cpp -- the reference side of the differential test of SH3/Pages/ComAccountRules.h (run_com_rules.py):
// CPageComMain::Validate's three patterns (PageComMain.cpp, the VC7.1 branch) with the real ATL 7.1 atlrx.h,
// built by VC7.1.  stdin: one sample per line, hex-encoded; stdout: per sample three digits (name, password,
// e-mail: 1 = Match).
#include <stdio.h>
#include <string.h>
#include <atlbase.h>
#include <atlrx.h>

static int Hex(int c) { return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10; }

int main()
{
    setvbuf(stdout, 0, _IONBF, 0);
    // the patterns exactly as Validate assembles them (CStringA += ...)
    const char* name = "^{[a-zA-Z]" "[a-zA-Z0-9_\\.\\-]" "[a-zA-Z0-9_\\.\\-]" "+}$";
    const char* pass = "^{[_\\.\\-]*(([0-9][0-9_\\.\\-]*[a-zA-Z])|([a-zA-Z][a-zA-Z_\\.\\-]*[0-9]))[a-zA-Z0-9_\\.\\-]*}$";
    const char* mail = "^{[a-zA-Z0-9]+([a-zA-Z0-9_\\.\\-]+)*}" "@{[a-zA-Z0-9]+((\\.|-)[a-zA-Z0-9]+)*}" "\\.{[a-zA-Z0-9]+}$";
    CAtlRegExp<> re[3];
    const char* pat[3] = { name, pass, mail };
    for (int k = 0; k < 3; k++)
        if (re[k].Parse(pat[k]) != REPARSE_ERROR_OK) {
            fprintf(stderr, "pattern %d: parse error\n", k);
            return 2;
        }
    static char line[4096], s[2048];
    while (fgets(line, sizeof line, stdin)) {
        int n = 0;
        for (int i = 0; line[i] && line[i + 1] && line[i] != '\n'; i += 2)
            s[n++] = (char)(Hex(line[i]) * 16 + Hex(line[i + 1]));
        s[n] = 0;
        CAtlREMatchContext<> mc;   // Validate reuses one context for the three; a fresh one per call is the same Match
        for (int k = 0; k < 3; k++)
            putchar(re[k].Match(s, &mc) ? '1' : '0');
        putchar('\n');
    }
    return 0;
}
