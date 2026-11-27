// Unit tests for the self-contained command logic of SH3Commands.cpp
// (command ids/flags, command name table, context bits, crew helpers).
// Built and run by run_tests.py with the original toolchain; the engine DLL
// imports SH3Commands.obj references are satisfied by generated stubs.
#include <stdio.h>
#include <string.h>
#include "SH3Commands.h"

char *NextCommandName(char *p, bool first);

static int s_failed, s_run;

#define CHECK(cond)                                                          \
    do {                                                                     \
        s_run++;                                                             \
        if (!(cond)) {                                                       \
            s_failed++;                                                      \
            printf("FAILED line %d: %s\n", __LINE__, #cond);                 \
        }                                                                    \
    } while (0)

static void TestIdMacros()
{
    CHECK(CMD_ID(CMD_Help) == CMD_Help);
    CHECK(CMD_ID(CMD_Fire_torpedo | CMDF_VOICE) == CMD_Fire_torpedo);
    CHECK(CMD_ID(CMD_Dive | CMDF_CREW | CMDF_VOICE) == CMD_Dive);
    CHECK(CONTEXT_BIT(0) == 0);
    CHECK(CONTEXT_BIT(1) == 1);
    CHECK(CONTEXT_BIT(2) == 2);
    CHECK(CONTEXT_BIT(5) == 16);
    CHECK(CMD_COUNT == 299);
}

static void TestNextCommandName()
{
    char list[] = "CMD_First_one, CMD_Second=7,\tCMD_Third";
    char *p = NextCommandName(list, true);
    CHECK(p && !strncmp(p, "First_one", 9));
    char *q = NextCommandName(p, false);
    CHECK(!strcmp(p, "First one"));            // '_' -> ' ', terminated at ','
    CHECK(q && !strncmp(q, "Second", 6));
    char *r = NextCommandName(q, false);
    CHECK(!strcmp(q, "Second"));               // "=7" cut off
    CHECK(r && !strcmp(r, "Third"));
    CHECK(NextCommandName(r, false) == 0);     // end of list
}

static void TestCommandNames()
{
    CHECK(SH3Commands::GetCommandID("Help") == 0);   // names not built yet
    SH3Commands::InitCommandNames();
    CHECK(!strcmp(SH3Commands::GetCommandName(CMD_Unknown), "Unknown"));
    CHECK(!strcmp(SH3Commands::GetCommandName(CMD_Pause_game), "Pause game"));
    CHECK(!strcmp(SH3Commands::GetCommandName(CMD_Crew_cmd_end), "Crew cmd end"));
    CHECK(!strcmp(SH3Commands::GetCommandName(CMD_Help | CMDF_VOICE), "Help"));

    CHECK(SH3Commands::GetCommandID("Help") == CMD_Help);
    CHECK(SH3Commands::GetCommandID("pause_GAME") == CMD_Pause_game);   // case-insensitive
    CHECK(SH3Commands::GetCommandID("Fire_torpedo,whatever") == CMD_Fire_torpedo);
    CHECK(SH3Commands::GetCommandID("Crew") == CMDF_CREW);
    CHECK(SH3Commands::GetCommandID("No_such_command") == 0);
    CHECK(SH3Commands::GetCommandID("") == 0);
    CHECK(SH3Commands::GetCommandID(0) == 0);

    CHECK(SH3Commands::GetCommandMask("Help,Console", ',') == (CMD_Help | CMD_Console));
    CHECK(SH3Commands::GetCommandMask(0, ',') == 0);
}

static void TestCrewHelpers()
{
    CHECK(GetCrewMemberOfCommand(CMD_Ahead_full) == 0);
    CHECK(GetCrewMemberOfCommand(CMD_Plot_course) == 1);
    CHECK(GetCrewMemberOfCommand(CMD_Fire_torpedo | CMDF_VOICE) == 2);
    CHECK(GetCrewMemberOfCommand(CMD_Watch_crew) == 3);
    CHECK(GetCrewMemberOfCommand(CMD_Gramophone_play) == 4);
    CHECK(GetCrewMemberOfCommand(CMD_Sonar_operator_end) == 5);
    CHECK(GetCrewMemberOfCommand(CMD_Help) == -1);
    CHECK(GetCrewMemberOfCommand(CMD_Crew_cmd_end) == -1);

    // sh3.exe 0x5437a0: Maneuver .. Sonar, the indices GetCrewMemberOfCommand returns
    CHECK(GetCrewGroup("AnySonar") == 5);
    CHECK(GetCrewGroup("anymaneuver") == 0);
    CHECK(GetCrewGroup("AnyNavigation") == GetCrewMemberOfCommand(CMD_Plot_course));
    CHECK(GetCrewGroup("Nobody") == -1);
}

// UI-12 (StabFmt.h): the checked format call, the string bound and the cut append.
#include "StabFmt.h"
static void TestStabFmt()
{
    char b[64];
    CHECK(!strcmp(StabFmt(b, sizeof(b), "%d knots", "d", 0, 12), "12 knots"));
    CHECK(!strcmp(StabFmt(b, sizeof(b), "%s at %d", "sd", StabSLen("Type VII"), "Type VII", 270), "Type VII at 270"));
    CHECK(!strcmp(StabFmt(b, sizeof(b), "%.1f km", "f", 0, 2.5), "2.5 km"));
    CHECK(!strcmp(StabFmt(b, sizeof(b), "%s %d", "d", 0, 5), "%s %d"));          // %s given an int: the plain text
    CHECK(!strcmp(StabFmt(b, sizeof(b), 0, "d", 0, 5), ""));                      // NULL format
    char lng[80];
    memset(lng, 'x', 79);
    lng[79] = 0;
    CHECK(!strcmp(StabFmt(b, sizeof(b), "<%s>", "s", StabSLen(lng), lng), "<%s>"));   // would not fit
    CHECK(!strcmp(StabFmtCut(b, 8, "<%s>", "s", StabSLen(lng), lng), "<xxxxxx"));    // round 3: cut, not plain
    CHECK(!strcmp(StabFmtCut(b, 8, "%d", "d", 0, 42), "42"));                     // fits although 12 + 1 > 8
    CHECK(!strcmp(StabFmtCut(b, sizeof(b), "%s at %d", "dd", 0, 1, 2), "%s at %d"));   // mismatch: plain
    CHECK(!strcmp(StabFmtCut(b, sizeof(b), 0, "", 0), ""));                        // NULL format
    CHECK(StabFmtNeed("%d", "d", 0) == 13 && StabFmtNeed("%s", "d", 0) == 0);
    // audit2 A2-EXE-12: the VC7.1 size prefixes (N, w, F, l, h, I64) and repeated prefixes
    CHECK(StabFmtNeed("%Ns", "d", 0) == 0);          // a %Ns still takes a string: refused for an int
    CHECK(StabFmtNeed("%ws", "s", 5) == 0);          // a wide string: refused
    CHECK(StabFmtNeed("%hhd", "d", 0) != 0);         // a repeated prefix is still an int conversion
    {   // more than the old 16 argument slots (the career summary passes 33)
        char big[64];
        CHECK(!strcmp(StabFmtCut(big, sizeof(big), "%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d", "dddddddddddddddddd", 0,
                                 1, 2, 3, 4, 5, 6, 7, 8, 9, 0, 1, 2, 3, 4, 5, 6, 7, 8), "123456789012345678"));
    }
    CHECK(StabSLen("ab", 0, "abcd") == 6 && StabSLen("abcdefgh") == 8);
    char t[8] = "abc";
    StabCat(t, sizeof(t), "\n", "defghij");
    CHECK(!strcmp(t, "abc\ndef"));                                                // cut to t[8]
}

int main()
{
    TestStabFmt();
    TestIdMacros();
    TestNextCommandName();
    TestCommandNames();
    TestCrewHelpers();
    printf("%d/%d checks passed\n", s_run - s_failed, s_run);
    return s_failed ? 1 : 0;
}
