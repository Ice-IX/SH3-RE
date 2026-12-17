// test_fixa_radio.cpp -- round 2 slice fix_a (formats row Mission::CRadioMessageList::Load): sh3.exe's campaign
// radio message reader (Mission/CampaignRadioMessages.cpp, included below with [Stability] settable:
// s_stabEnabled, s_stabSw_FixRadioFileLastLine, s_stabSw_FixRadioLineNoText) on a fixture file written into the run
// folder.
//   format: one message per line "year month day hour deferred range minute [@from@] [^title^] text", '|' = a new
//   line, '#' = a comment; fewer than 7 numbers or an unclosed '@' / '^' skip the line; the list is sorted by date
//   (year, month, day, hour, minute), of equal dates the later line first;
//   FA-sim-1 (B, FixRadioLineNoText, default 1; TEST_DECISIONS.md item 11): 1.4b gives a line without a text the
//   leftover of an earlier longer line from the line buffer; with the switch on such a line is skipped;
//   MIS-21 (B, FixRadioFileLastLine, default 1): after a last line that ends with a newline 1.4b parses the old
//   buffer once more (the last message twice); with the switch on it stops.
// Built and run by run_fixa_native.py.
// LINK:
// INCLUDE: ../../lib/include MessageNet Menubase Mission
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void *FakeAlloc(unsigned int n, char const *, int) { return calloc(1, n ? n : 1); }
static void FakeFree(void *p) { free(p); }
extern "C" void *fx_EngAlloc = (void *)FakeAlloc, *fx_EngFree = (void *)FakeFree;
#pragma comment(linker, "/alternatename:__imp_?EngAlloc@@YAPAXIPBDH@Z=_fx_EngAlloc")
#pragma comment(linker, "/alternatename:__imp_?EngFree@@YAXPAX@Z=_fx_EngFree")
#include "../../silenthunter_root/silenthunter3/src/Mission/CampaignRadioMessages.cpp"
#include "test_fixa_radio_stubs.h"

static int s_failed, s_run;
static void Check(bool ok, const char *what)
{
    s_run++;
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}
static bool Eq(const char *a, const char *b) { return a && b ? !strcmp(a, b) : a == b; }

static const char *FILE_TEXT =
    "# campaign radio messages\n"
    "   # an indented comment\n"
    "1940 5 3 12 0 100 0 Hello|World\n"
    "1939 9 1 6 1 50.5 30 @BdU@ ^Order^ Proceed to grid AN 15\n"
    "1939 9 1 6 0 100 30 ^Only a title^ Body text\n"
    "1940 5 3 12 0 100 0 Same date, later in the file\n"
    "1940 5 3 too few numbers\n"
    "1941 1 1 0 0 100 0\n"                       // (no text: FA-sim-1)
    "1941 1 1 0 0 100 0 @unclosed sender text\n" // (skipped)
    "1942 2 2 2 0 100 5 Last\n";

static void Write(const char *name, const char *text)
{
    FILE *f = fopen(name, "wb");
    fputs(text, f);
    fclose(f);
}

static int Load(int sw, CRadioMessageList *&l, int noText = 0)
{
    s_stabEnabled = 1;
    s_stabSw_FixRadioFileLastLine = sw;
    s_stabSw_FixRadioLineNoText = noText;
    l = new CRadioMessageList;
    l->Load((char *)"radio.txt");
    if (getenv("FIXA_TRACE"))
        for (int i = 0; i < l->m_msgs.size(); i++)
            printf("%d: %d.%d.%d %d:%d def %d range %g from [%s] title [%s] text [%s]\n", i, l->m_msgs[i]->m_nYear, l->m_msgs[i]->m_nMonth,
                   l->m_msgs[i]->m_nDay, l->m_msgs[i]->m_nHour, l->m_msgs[i]->m_nMinute, l->m_msgs[i]->m_nDeferred, l->m_msgs[i]->m_fRange,
                   l->m_msgs[i]->m_pszFrom ? l->m_msgs[i]->m_pszFrom : "-", l->m_msgs[i]->m_pszTitle ? l->m_msgs[i]->m_pszTitle : "-",
                   l->m_msgs[i]->m_pszText);
    return l->m_msgs.size();
}

int main()
{
    Write("radio.txt", FILE_TEXT);
    CRadioMessageList *l;
    int n = Load(1, l);
    Check(n == 6, "Load: 6 messages (comments, a short line and an unclosed '@' skipped)");
    if (n == 6) {
        CCampaignRadioMsg *a = l->m_msgs[0], *b = l->m_msgs[1], *c = l->m_msgs[2], *d = l->m_msgs[3], *e = l->m_msgs[4];
        Check(b->m_nYear == 1939 && b->m_nDeferred == 1 && b->m_fRange == 50.5f && b->m_nMinute == 30 && Eq(b->m_pszFrom, "BdU")
              && Eq(b->m_pszTitle, "Order") && Eq(b->m_pszText, " Proceed to grid AN 15"),
              "Load: numbers, @from@, ^title^ and the text after them");
        Check(a->m_nDeferred == 0 && a->m_pszFrom == 0 && Eq(a->m_pszTitle, "Only a title") && Eq(a->m_pszText, " Body text"),
              "Load: a title without a sender; of two equal dates the later line comes first (inserted before the first not-earlier)");
        Check(d->m_nYear == 1940 && d->m_nMonth == 5 && d->m_nDay == 3 && d->m_nHour == 12 && Eq(d->m_pszText, "Hello\nWorld")
              && Eq(c->m_pszText, "Same date, later in the file"), "Load: '|' becomes a new line; equal dates reversed");
        // FA-sim-1: a line of 7 numbers without a text: the token scan runs on past the line's newline and NUL into the
        // rest of the 64 KB line buffer, so the message takes the leftover text of an earlier, longer line (1.4b, kept)
        Check(e->m_nYear == 1941 && Eq(e->m_pszText, "later in the file"),
              "FA-sim-1 off (1.4b): a line without a text takes the leftover of an earlier longer line");
        Check(Eq(l->m_msgs[5]->m_pszText, "Last") && l->m_msgs[5]->m_nMinute == 5, "Load: the last line (newline-terminated) read once");
    }
    n = Load(1, l, 1);
    Check(n == 5 && l->m_msgs[3]->m_nYear == 1940 && Eq(l->m_msgs[4]->m_pszText, "Last"),
          "FA-sim-1 on (FixRadioLineNoText): the line without a text makes no message (5 messages)");
    for (int i = 0; i < n; i++)
        Check(l->m_msgs[i]->m_nYear != 1941, "FA-sim-1 on: no message of the text-less 1941 line");
    Write("radio3.txt", "1941 1 1 0 0 100 0\n1942 2 2 2 0 100 5 Next\n");
    s_stabSw_FixRadioLineNoText = 0;
    memset(g_szRadioLine, 0, sizeof(g_szRadioLine));    // (nothing left over)
    l = new CRadioMessageList;
    l->Load((char *)"radio3.txt");
    Check(l->m_msgs.size() == 1 && Eq(l->m_msgs[0]->m_pszText, "Next"),
          "FA-sim-1 off: with nothing left over in the buffer 1.4b skips a line without a text too");
    n = Load(0, l);
    Check(n == 7 && Eq(l->m_msgs[5]->m_pszText, "Last") && Eq(l->m_msgs[6]->m_pszText, "Last"),
          "MIS-21 off (1.4b): after a newline-terminated last line the old buffer is parsed again (Last twice)");
    Write("radio2.txt", "1942 2 2 2 0 100 5 No newline");
    s_stabSw_FixRadioFileLastLine = 1;
    l = new CRadioMessageList;
    l->Load((char *)"radio2.txt");
    Check(l->m_msgs.size() == 1, "Load: a last line without a newline is read");
    l = new CRadioMessageList;
    l->Load((char *)"missing.txt");
    Check(l->m_msgs.size() == 0, "Load: a missing file gives an empty list");
    printf("test_fixa_radio: %d checks, %d failed\n", s_run, s_failed);
    return s_failed ? 1 : 0;
}
