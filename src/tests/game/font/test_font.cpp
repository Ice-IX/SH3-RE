// Unit tests for the backtick markup handling of font.cpp: CTextCursor::ParseTag,
// GetLength (visible-length counter), Next/Prev/Seek.
// Built and run by run_tests.py with the original toolchain (ColorToQuat is stubbed:
// ARGB bytes / 255 into x=r, y=g, z=b, w=a).
#include <stdio.h>
#include <math.h>
#include "font.h"

static int s_failed, s_run;

#define CHECK(cond)                                                          \
    do {                                                                     \
        s_run++;                                                             \
        if (!(cond)) {                                                       \
            s_failed++;                                                      \
            printf("FAILED line %d: %s\n", __LINE__, #cond);                 \
        }                                                                    \
    } while (0)

static bool Near(float a, float b) { return fabs(a - b) < 1e-4f; }

static void TestGetLength()
{
    CTextCursor a("Hello");
    CHECK(a.GetLength() == 5);
    CTextCursor b("");
    CHECK(b.GetLength() == 0);
    // Characters inside a tag are skipped; the closing backtick itself is counted.
    CTextCursor c("ab`C0xff00ff00`cd");
    CHECK(c.GetLength() == 5);
    CTextCursor d("`T40`x");
    CHECK(d.GetLength() == 2);
}

static void TestParseTag()
{
    CTextCursor t("`T40`x");
    CHECK(t.ParseTag() == 4);           // up to (not including) the closing backtick
    CHECK(t.m_tab == 40);

    CTextCursor c("`C0x80ff0000`z", 0xff00ff00);
    CHECK(c.ParseTag() == 12);
    CHECK(Near(c.m_quat.x, 1.0f));      // red from the tag
    CHECK(Near(c.m_quat.y, 0.0f));
    // alpha: tag alpha (0x80) scaled by the base colour's low byte (0x00) / 255
    CHECK(Near(c.m_quat.w, 0.0f));

    CTextCursor r("`C`x", 0x40112233);  // `C` alone: back to the base colour
    CHECK(r.ParseTag() == 2);
    CHECK(Near(r.m_quat.z, 0x33 / 255.0f));

    CTextCursor e("``");                // empty code
    CHECK(e.ParseTag() == 1);
    CTextCursor u("`Xabc");             // unterminated: length up to the end
    CHECK(u.ParseTag() == 5);
}

static void TestNextPrev()
{
    char text[] = "a`T16`b`C0xff0000ff`c";
    CTextCursor c(text);
    CHECK(c.Cur() == 'a');
    c.Next();
    CHECK(c.Cur() == 'b');
    CHECK(c.m_tab == 16);
    CHECK(c.m_count == 1);
    c.Next();
    CHECK(c.Cur() == 'c');
    CHECK(c.m_tab == 0);
    CHECK(Near(c.m_quat.z, 1.0f));
    c.Next();
    CHECK(c.Cur() == 0);
    CHECK(c.m_count == 3);

    c.Prev();
    CHECK(c.Cur() == 'c');
    CHECK(c.m_count == 2);

    // A leading tag is only skipped by the first Next(): position 0 is the backtick.
    CTextCursor l("`T8`xy");
    CHECK(l.Seek(0) == '`');
    CHECK(l.Seek(1) == 'x');
    CHECK(l.m_count == 1);
    CHECK(l.Seek(2) == 'y');

    CHECK(c.Seek(2) == 'c');
    CHECK(c.m_count == 2);
    CHECK(c.Seek(0) == 'a');
    CHECK(c.m_count == 0);
    CHECK(c.Seek(-1) == 'a');           // negative: no reset, current char
}

int main()
{
    TestGetLength();
    TestParseTag();
    TestNextPrev();
    printf("%d/%d checks passed\n", s_run - s_failed, s_run);
    return s_failed ? 1 : 0;
}
