// Unit tests for menubase/menumanagers.cpp (CMenuInput, CMenuFontList, CMenuStrings),
// built with the original toolchain and linked against the reconstructed TU itself.
#include <stdio.h>
#include <string.h>
#include "../../silenthunter_root/silenthunter3/src/menubase/menuruntime.h"

extern int g_StubAllocs;
extern int g_StubDraws;
extern int g_StubFonts;

static int g_failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_failures++; } } while (0)

static sInput g_input;          // fake engine input: tests write keys[] and the mouse position

static void ResetInput()
{
    memset(g_input.keys, 0, sizeof(g_input.keys));
    g_input.mouseX = g_input.mouseY = 0;
    sInput::Input = &g_input;
}

static void TestClearKeysOnlyTouchesMenuKeys()
{
    CMenuInput in;
    memset(in.m_pressed, 1, sizeof(in.m_pressed));
    memset(in.m_released, 1, sizeof(in.m_released));
    in.ClearKeys();
    CHECK(!in.m_pressed[VK_ESCAPE] && !in.m_released[VK_RETURN]);
    CHECK(!in.m_pressed['A'] && !in.m_pressed['Z'] && !in.m_pressed['0']);
    CHECK(in.m_pressed[VK_F1] && in.m_released[VK_SHIFT]);     // not menu keys
    CHECK(g_MenuKeyCount == 53);
}

static void TestShowMenuCursor()
{
    CMenuInput in;
    CHECK(in.ShowMenuCursor(1) == true);
    CHECK(in.ShowMenuCursor(-1) == true);          // -1 only queries
    CHECK(in.ShowMenuCursor(0) == false);
    CHECK(in.ShowMenuCursor(-1) == false);
}

static void TestDragThreshold()
{
    ResetInput();
    CMenuInput in;
    g_input.mouseX = 100; g_input.mouseY = 200;
    in.UpdateMouse();
    in.StartLeftClick();
    CHECK(in.m_pressX == 100 && in.m_pressY == 200 && (in.m_events & MIE_LCLICK));
    g_input.mouseX = 103; g_input.mouseY = 203;    // |dx| <= 4, |dy| <= 3: still a click
    in.UpdateMouse();
    CHECK(!in.m_dragging);
    g_input.mouseX = 105;                          // |dx| = 5: a drag
    in.UpdateMouse();
    CHECK(in.m_dragging && in.m_dragX == 5 && in.m_dragY == 3);
    in.m_lButton = false;                          // released: final offset, drag over
    g_input.mouseX = 90; g_input.mouseY = 190;
    in.UpdateMouse();
    CHECK(!in.m_dragging && in.m_dragX == -10 && in.m_dragY == -10);
}

static void TestKeyRepeatAndRelease()
{
    ResetInput();
    CMenuInput in;
    in.Update(0.0f);                               // first frame (no cursors to load)
    g_input.keys[VK_RETURN] = 1.0f;
    in.Update(0.1f);
    CHECK(in.m_pressed[VK_RETURN]);                // went down this frame
    in.Update(0.1f);
    CHECK(!in.m_pressed[VK_RETURN]);               // held: auto-repeat not due yet
    in.Update(0.1f);
    in.Update(0.1f);                               // 0.25 - 0.3 < 0: countdown restarts
    in.Update(0.1f);
    CHECK(in.m_pressed[VK_RETURN]);                // repeated
    g_input.keys[VK_RETURN] = 0.0f;
    in.Update(0.1f);
    CHECK(in.m_released[VK_RETURN] && !in.m_pressed[VK_RETURN]);
    in.Update(0.1f);
    CHECK(!in.m_released[VK_RETURN]);
}

static void TestMouseButtonEvents()
{
    ResetInput();
    CMenuInput in;
    in.Update(0.0f);
    g_input.keys[1] = 1.0f;                        // left button down
    in.Update(0.05f);
    CHECK((in.m_events & MIE_LCLICK) && in.m_lButton);
    in.Update(0.05f);
    CHECK(in.m_events == 0 && in.m_pressTime > 0.04f);
    g_input.keys[1] = 0.0f;
    in.Update(0.05f);
    CHECK((in.m_events & MIE_LRELEASE) && !in.m_lButton);
}

static void TestLockSkipsOneFrame()
{
    ResetInput();
    CMenuInput in;
    in.Update(0.0f);
    in.Lock();
    CHECK(g_MenuInputLocked && g_MenuInputCaptured_g3);
    g_input.keys['A'] = 1.0f;
    in.ShowMenuCursor(1);
    in.Update(0.1f);                               // locked: the new key is ignored
    CHECK(!in.m_pressed['A'] && !g_MenuInputLocked);
    in.Update(0.1f);
    CHECK(in.m_pressed['A']);
}

static void TestStringsBounds()
{
    CMenuStrings s;
    char* table[3] = { "a", "b", "c" };
    CHECK(s.GetString(0) == 0);                    // nothing loaded
    s.m_strings = table;
    s.m_count = 3;
    CHECK(s.GetString(2) == table[2]);
    CHECK(s.GetString(3) == 0 && s.GetString(-1) == 0);
    s.m_strings = 0;
}

static void TestFontListOwnsFonts()
{
    {
        CMenuFontList fonts;
        fonts.Alloc(2);
        fonts.Add("a");
        fonts.Add("b");
        fonts.Add("c");                            // full: ignored
        CHECK(fonts.m_count == 2 && fonts.m_fonts[1] != 0 && g_StubFonts == 2);
        fonts.Add(0);
        CHECK(fonts.m_count == 2);
    }
    CHECK(g_StubFonts == 0);                       // ~CMenuFontList deleted every font
}

int main()
{
    TestClearKeysOnlyTouchesMenuKeys();
    TestShowMenuCursor();
    TestDragThreshold();
    TestKeyRepeatAndRelease();
    TestMouseButtonEvents();
    TestLockSkipsOneFrame();
    TestStringsBounds();
    TestFontListOwnsFonts();
    if (g_failures)
        printf("%d check(s) failed\n", g_failures);
    else
        printf("all tests passed\n");
    return g_failures ? 1 : 0;
}
