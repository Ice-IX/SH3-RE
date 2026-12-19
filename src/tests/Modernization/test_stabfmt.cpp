// Unit test of sh3commands/StabFmt.h's slot model (UI-12's format guard) on the architecture it is built for
// (run_tests.py: VC7.1, VS2022 x86 and VS2022 x64).  x64 audit DECL-1: a variadic double takes two 4-byte stack
// slots on x86 and one 8-byte slot on x64; the guard modelled x86 only, so on x64 a %s after an integer
// conversion over a double could be accepted while it read past the arguments.  Each case states the guard's
// verdict for the build's own calling convention; an accepted format is then really printed with the arguments
// the kinds describe (a wrong acceptance reads a non-string slot as a string and crashes here).
#include <stdio.h>
#include <string.h>
#define STAB_ENABLED
#include "../../silenthunter_root/silenthunter3/src/sh3commands/StabFmt.h"

static int g_failures, g_checks;

#ifdef _WIN64
static const bool X64 = true;
#else
static const bool X64 = false;
#endif

// kinds "sfss": "a", 1.5, "b", "c"
static void Case4(const char *f, bool okX86, bool okX64)
{
    bool want = X64 ? okX64 : okX86;
    bool got = StabFmtNeed(f, "sfss", 8) != 0;
    g_checks++;
    if (got != want) {
        printf("FAIL \"%s\" (sfss): guard %d, expected %d\n", f, got, want);
        g_failures++;
    } else if (got) {
        char buf[256];
        sprintf(buf, f, "a", 1.5, "b", "c");
    }
}

// kinds "sfs": "a", 1.5, "b"
static void Case3(const char *f, bool okX86, bool okX64)
{
    bool want = X64 ? okX64 : okX86;
    bool got = StabFmtNeed(f, "sfs", 8) != 0;
    g_checks++;
    if (got != want) {
        printf("FAIL \"%s\" (sfs): guard %d, expected %d\n", f, got, want);
        g_failures++;
    } else if (got) {
        char buf[256];
        sprintf(buf, f, "a", 1.5, "b");
    }
}

int main()
{
    // matching formats: both accept
    Case4("%s %.1f %s %s", true, true);
    Case4("%s %f %s %s", true, true);
    Case3("%s %e %s", true, true);
    // two integer conversions over the double: x86 reads its two halves, then the strings; on x64 the second
    // %d takes "b" and the last %s would read past the arguments (refused)
    Case4("%s %d%d %s %s", true, false);
    // one integer conversion over the double: x86's %s would take the double's high half (refused); x64's takes "b"
    Case3("%s %d %s", false, true);
    // a float conversion on a string: both refuse
    Case4("%f %s %s %s", false, false);
    printf("%d checks, %d failures (%s)\n", g_checks, g_failures, X64 ? "x64" : "x86");
    return g_failures ? 1 : 0;
}
