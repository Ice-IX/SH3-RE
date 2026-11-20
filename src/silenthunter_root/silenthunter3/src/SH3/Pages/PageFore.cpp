// PageFore.cpp -- the "Page fore" menu page (id 0x62000000, 0x4565f0-0x456910): the
// foreground title line that scrolls in from the right.
// TU and class names reconstructed.
#include "PageFore_inl.h"        // PagesD_ext.h, PageFore.h and the TU's inlines: the TU's own PCH (SH3/build.json)
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_LW(v)                           v
#endif
#line 5

float RandomFloat(float lo, float hi);  // 0x417ee0 (PageBarracks.cpp, worker B)


// FUNCTION: SH3 0x004565f0
CPageFore::CPageFore(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x62000000)
{
    m_closeOnFadeOut = true;
    if (!g_5449b4)
        m_title = CreateMenuTitle(this, 0x62000014, 13);
}

// FUNCTION: SH3 0x00456650
void CPageFore::SaveScrollOrigin()
{
    m_title = FindByID(0x62000014, NULL, false);
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00456670 (title-bar width: one expression, the font read for each call)
void CPageFore::ResetAlpha()
{
    m_title->MoveTo(MOD_LW(1024.0f), 50.0f, 0, 32.0f, 0);   // (modernization build: the layout's right edge)
    MenuItem* t = m_title;
    m_scroll = 0;
    float w = (float)(((MenuFontMetrics*)t->m_font)->GetTextWidth(t->m_text, 1.0f)
                      - ((MenuFontMetrics*)t->m_font)->GetTextWidth(t->m_text + 1, 1.0f));
    m_title->MoveTo(MOD_LW(1024.0f) - w, 50.0f, w, 32.0f, 0.16f);
    MenuPage::ResetAlpha();
    Show(true, 0, true);
}

// FUNCTION: SH3 0x00456720
void CPageFore::Refresh()
{
    Show(false, 0.1f, true);
    m_title->m_state = 0;
    MenuPage::Refresh();
}

// Scalar deleting destructor:
// FUNCTION: SH3 0x00456750 CPageFore::`scalar deleting destructor'

// The typewriter effect: every time the title item finishes a move (END_TRANSLATION), one more
// character is revealed by moving the item left by that character's width (each step takes
// 0.16 s * a random factor 0.875..1.125); after the last character the line slides to x = 25.
// Screen coordinates are the 1024 x 768 menu space.
// FUNCTION: SH3 0x00456790
int CPageFore::Message(int msg, unsigned int id, unsigned int p)
{
    if (msg == END_TRANSLATION && id == 0x62000014) {
        float x, y;
        m_title->GetAbsPos(&x, &y);
        int n = ++m_scroll;
        if (x <= 1.0f)
            return MenuGroup::Message(msg, id, p);
        MenuItem* t = m_title;
        char* text = t->m_text;
        if (n > (int)strlen(text) - 1 && x >= 1.0f) {
            t->MoveTo(25.0f, t->m_y, MOD_LW(1024.0f), 32.0f, 0.2f);
        } else {
            CPageFore* page = CheckedFore(this);
            t = page->m_title;
            float w = (float)(((MenuFontMetrics*)t->m_font)->GetTextWidth(t->m_text + page->m_scroll, 1.0f)
                              - ((MenuFontMetrics*)t->m_font)->GetTextWidth(text + n + 1, 1.0f));
            m_title->MoveTo(x - w, m_title->m_y, MOD_LW(1024.0f) - x + w, 32.0f, RandomFloat(0.875f, 1.125f) * 0.16f);
        }
    }
    return MenuGroup::Message(msg, id, p);
}

// Identical to other pages' functions; /OPT:ICF kept the copy at these addresses.
// FUNCTION: SH3 0x00476980
void CPageFore::Action(float dt)
{
    if (IsShownFore(this))
        MenuPage::Action(dt);
}

// FUNCTION: SH3 0x00477500
void CPageFore::Back()
{
    BackFore(this);
}
