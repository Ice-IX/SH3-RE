// test_fixb_radio.cpp -- FixRadioFileLastLine (MIS-21): CRadioMessageList::Load (sh3.exe 0x4c8940,
// Mission\CampaignRadioMessages.cpp) on a made-up radio message file.
//
// 1.4b (Enabled=0, and the switch off): `while (!feof(fp))` around an fgets whose result is not tested.  After a last
// line that ends with a newline, feof is still false, fgets reads nothing and returns NULL, and the old buffer
// (g_szRadioLine, the last message) is parsed again: the last message is in the list twice.  The switch on: the loop
// stops when fgets reads nothing (docs/stability/GAMEPLAY_FIXES.md FixRadioFileLastLine).  A file whose last line has
// no newline ends with feof set: one copy either way.
#include "fixb_native.h"
#include "CampaignRadioMessages.h"

// messages read, * 10, + those whose text starts with 'last' (1.4b's second parse of a line finds the text cut at
// its first '|': the first parse made it a newline)
static int Count(const char *text, const char *last)
{
    WriteText("radio.txt", text);
    CRadioMessageList *l = new CRadioMessageList;
    l->Load((char *)"radio.txt");
    int n = l->m_msgs.size(), dup = 0;
    for (int i = 0; i < n; i++)
        if (!strncmp(l->m_msgs[i]->m_pszText, last, strlen(last)))
            dup++;
    printf("       %d messages, %d with the last text (\"%s...\")\n", n, dup, last);
    return n * 10 + dup;
}

static void Child(int enabled, int sw)
{
    bool fixed = enabled && sw;
    const char *nl = "# radio messages\n"
                     "1939 9 3 12 0 100.0 0 @BdU@ ^War^ England has declared war\n"
                     "1939 9 4 8 0 100.0 30 Second message|two lines\n";
    int r = Count(nl, "Second message");
    CHECK(r == (fixed ? 21 : 32), fixed ? "last line with a newline: two messages, the last one once"
                                        : "1.4b: last line with a newline: the last message read twice (three)");
    const char *nonl = "1939 9 3 12 0 100.0 0 First\n"
                       "1939 9 4 8 0 100.0 30 Last without newline";
    r = Count(nonl, "Last without newline");
    CHECK(r == 21, "last line without a newline: two messages, the last one once (both)");
    r = Count("", "Last without newline");
    CHECK(r == (fixed ? 0 : 11), fixed ? "an empty file: no message"
                                    : "1.4b: an empty file: the previous file's buffer parsed: one stale message");
}
