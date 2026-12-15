// test_fixa_font.cpp -- SIM-221 (category B, [Stability] FixLongOneLineText, GAMEPLAY_FIXES.md#sim-221): sh3.exe's
// CFontBase::ComputeLines (game/font.cpp, included below with the stability fixes: the test sets the switch
// variable and [Stability] Enabled), on a font of fixed 10-texel glyphs:
//   off (the switch 0) = 1.4b: a one-line label of 200 visible characters gets the last index (char)200 - 1 = -57
//       (CTextCursor::GetLength's char); in a box narrower than one glyph every glyph breaks the line again
//       until the line table is full; a text of more lines than the table writes the closing entry at index 0x400;
//   on: the one-line last index is 199 (an int count); a glyph wider than the box stays on its empty line; the
//       closing entry stays inside m_lineEnds;
//   both: ordinary texts (newlines, char wrap, word wrap) give the same lines.
// Built and run by run_fixa_native.py.
// LINK:
// INCLUDE: ../../lib/include MessageNet Menubase
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../silenthunter_root/silenthunter3/src/Kernel/Kernel.h"
static void FakeColorToQuat(unsigned int, Quat &q, bool) { memset(&q, 0, sizeof q); }
static void *FakeAlloc(unsigned int n, char const *, int) { return malloc(n ? n : 1); }
static void FakeFree(void *p) { free(p); }
extern "C" void *fx_ColorToQuat = (void *)FakeColorToQuat, *fx_EngAlloc = (void *)FakeAlloc, *fx_EngFree = (void *)FakeFree;
#pragma comment(linker, "/alternatename:__imp_?ColorToQuat@@YAXIAAUQuat@@_N@Z=_fx_ColorToQuat")
#pragma comment(linker, "/alternatename:__imp_?EngAlloc@@YAPAXIPBDH@Z=_fx_EngAlloc")
#pragma comment(linker, "/alternatename:__imp_?EngFree@@YAXPAX@Z=_fx_EngFree")
#include "../../silenthunter_root/silenthunter3/src/game/font.cpp"
#include "test_fixa_font_stubs.h"

static int s_failed, s_run;
static void Check(bool ok, const char *what)
{
    s_run++; if (getenv("FIXA_TRACE")) printf("check %d: %s\n", s_run, what), fflush(stdout);
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}

struct TFont : CFontBase {
    CGlyph g[0xe0];
    TFont()
    {
        for (int i = 0; i < 0xe0; i++) {
            g[i].m_w = 10;
            m_glyphs[i] = &g[i];
        }
        m_loaded = true;
        m_spacing = 0;
        m_lineEnds[FONT_MAX_LINES - 1] = 0x5a5a;
    }
    virtual void Reload(char *) {}
};

static int Lines(TFont &f, int fix, const char *text, float w, unsigned short flags, int *ends)
{
    s_stabEnabled = 1;
    s_stabSw_FixLongOneLineText = fix;
    int n = f.ComputeLines(0, 0, w, 100, (char *)text, flags, 1.0f, 1.0f);
    if (ends)
        for (int i = 0; i < n && i < 8; i++)
            ends[i] = f.m_lineEnds[i];
    return n;
}

int main()
{
    static TFont f;     // (big: the line table)
    char longText[260];
    memset(longText, 'x', 200), longText[200] = 0;
    int e[8];
    Check(Lines(f, 0, longText, 50, FONT_ONELINE, e) == 1 && e[0] == -57,
          "off: a one-line label of 200 characters: last index -57 (1.4b's char count)");
    Check(Lines(f, 1, longText, 50, FONT_ONELINE, e) == 1 && e[0] == 199, "on: a one-line label of 200 characters: 199");
    const char *tagged = "ab`C0xff0000`cd";
    int a[8], b[8];
    Check(Lines(f, 0, tagged, 50, FONT_ONELINE, a) == 1 && Lines(f, 1, tagged, 50, FONT_ONELINE, b) == 1 && a[0] == b[0],
          "a short tagged one-line label: on = off");
    // a box narrower than one glyph (5 < 10)
    int n0 = Lines(f, 0, "ab", 5, 0, e);
    Check(n0 == 1 && e[0] == -1, "off: a box narrower than a glyph: one line ending at index -1, nothing drawn (1.4b)");
    int n1 = Lines(f, 1, "ab", 5, 0, e);
    Check(n1 == 2 && e[0] == 0 && e[1] == 1, "on: a box narrower than a glyph: one glyph per line, 2 lines");
    // more lines than the table: the closing entry
    static char many[3 * FONT_MAX_LINES + 40];
    for (int i = 0; i < FONT_MAX_LINES + 10; i++)
        memcpy(many + 3 * i, "ab\n", 3);
    many[3 * (FONT_MAX_LINES + 10)] = 0;
    int nm = Lines(f, 1, many, 100, 0, 0);
    Check(nm == FONT_MAX_LINES, "on: 0x40A lines: 0x400 lines (the closing entry inside m_lineEnds)");
    int no = Lines(f, 0, many, 100, 0, 0);
    Check(no == 3 * FONT_MAX_LINES, "off: 0x40A lines: 1.4b's closing entry at index 0x400 overwrites m_lineCount (3072 lines reported)");
    // ordinary texts: on = off
    const char *texts[] = {"hello world\nsecond line", "a long line that wraps in a narrow box", "one, two, three four"};
    unsigned short fl[] = {0, FONT_WORDWRAP, 0};
    float ws[] = {300, 120, 75};
    for (int i = 0; i < 3; i++) {
        for (int k = 0; k < 2; k++) {
            int x[8], y[8];
            int p = Lines(f, 0, texts[i], ws[i], fl[i] | (k ? FONT_WORDWRAP : 0), x);
            int q = Lines(f, 1, texts[i], ws[i], fl[i] | (k ? FONT_WORDWRAP : 0), y);
            char what[120];
            sprintf(what, "ordinary text %d (%s): on = off (%d lines)", i, k ? "word wrap" : "char wrap", p);
            Check(p == q && p > 1 && !memcmp(x, y, sizeof(int) * (p < 8 ? p : 8)), what);
        }
    }
    for (int i = 0; i < 0xe0; i++)
        f.m_glyphs[i] = 0;      // (~CFontBase deletes its glyphs: these are the test's own)
    printf("test_fixa_font: %d checks, %d failed\n", s_run, s_failed);
    return s_failed ? 1 : 0;
}
