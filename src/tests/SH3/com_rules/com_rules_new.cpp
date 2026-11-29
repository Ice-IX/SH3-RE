// com_rules_new.cpp -- the new side of the differential test (run_com_rules.py): SH3/Pages/ComAccountRules.h, the
// hand-written checks the VS2022 build of CPageComMain::Validate uses.  Same input and output as com_rules_atl.cpp.
#include <stdio.h>
#include "../../../silenthunter_root/silenthunter3/src/SH3/Pages/ComAccountRules.h"

static int Hex(int c) { return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10; }

int main()
{
    static char line[4096], s[2048];
    while (fgets(line, sizeof line, stdin)) {
        int n = 0;
        for (int i = 0; line[i] && line[i + 1] && line[i] != '\n'; i += 2)
            s[n++] = (char)(Hex(line[i]) * 16 + Hex(line[i + 1]));
        s[n] = 0;
        putchar(ComNameRule(s) ? '1' : '0');
        putchar(ComPasswordRule(s) ? '1' : '0');
        putchar(ComEmailRule(s) ? '1' : '0');
        putchar('\n');
    }
    return 0;
}
