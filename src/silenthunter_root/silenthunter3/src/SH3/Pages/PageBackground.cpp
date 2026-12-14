// PageBackground.cpp -- "Page background" and "Page foreground" (ids 0xf0000000, 0x60000000).
// TU name reconstructed; code 0x44aef0-0x44b1a9, .rdata 0x520f24-0x52108f.
#include "PageBackground.h"
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_LW(v)                           v
#define MOD_LH(v)                           v
#endif
char g_maskFile[256] = "DATA/Menu/Data/mask512.tga";   // 0x53cab0: the object's .data (256 bytes; the mask's file name is this buffer, not a literal; name invented)
// FUNCTION: SH3 0x0044aef0
void CPageBackground::SaveScrollOrigin()
{
    m_movie = (CMenuMovie*)FindByID(0xf0000002, 0, 0);
    m_movie->Load(0, "DATA/MOVIES/BACKGRND/back1.bik", 0, 0, -64);
    m_mask = (MenuStaticBmp*)FindByID(0xf0000001, 0, 0);
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x0044af40
void CPageBackground::Refresh()
{
    Show(false, 0.1f, true);
    MenuPage::Refresh();
    if (!g_bMenusFromIni && m_movie) {
        delete m_movie;
        m_movie = 0;
    }
}

// FUNCTION: SH3 0x0044af80
CPageForeground::CPageForeground(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x60000000)
{
    m_closeOnFadeOut = true;
}

// FUNCTION: SH3 0x0044afc0 CPageForeground::Refresh
// (defined in-class in PageBackground.h: as a vftable-only inline it is emitted after the
// constructor and before ??_GCPageForeground, which is the original order)

// Folded (ICF) with an identical function of a later TU:
// CPageForeground::ResetAlpha -> 0x44d6e0 (event camera TU, annotated there);
// CPageForeground::SaveScrollOrigin -> 0x4c4d80 (empty function).
void CPageForeground::ResetAlpha()
{
    MenuPage::ResetAlpha();
    Show(true, 0, true);
}

// FUNCTION: SH3 0x0044afe0 CPageForeground::`scalar deleting destructor'

// FUNCTION: SH3 0x0044b020
CPageBackground::CPageBackground(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0xf0000000)
{
    m_closeOnFadeOut = true;
    if (!g_bMenusFromIni) {
        m_mask = new MenuStaticBmp(this, NULL, 0xf0000001);
        if (m_mask) {
            m_mask->SetBitmap(0, g_maskFile, 1, 9, (unsigned int)-2, 0, 0, 1.0f, 1.0f);
            m_mask->MoveTo(0, MOD_LH(768.0f), MOD_LW(1024.0f), MOD_LH(768.0f), 0);   // (modernization build: the layout size)
        }
    }
}

// FUNCTION: SH3 0x0044b0e0 CPageBackground::`scalar deleting destructor'

// FUNCTION: SH3 0x0044b120
void CPageBackground::ResetAlpha()
{
    if (!g_bMenusFromIni) {
        m_movie = new CMenuMovie(this, NULL, 0xf0000002);
        if (m_movie) {
            m_movie->Load(0, "DATA/MOVIES/BACKGRND/back1.bik", 0, 0, -64);
            m_movie->MoveTo(574.0f, 738.0f, 470.0f, 470.0f, 0);
        }
    }
    MenuPage::ResetAlpha();
    Show(true, 0, true);
}

// Folded (ICF) with identical functions of later TUs:
// CPageBackground::Action -> 0x476980, CPageBackground::Back -> 0x477500.
void CPageBackground::Action(float dt)
{
    if (m_state == 1)
        MenuPage::Action(dt);
}

void CPageBackground::Back()
{
    MenuPage::Back();
}
