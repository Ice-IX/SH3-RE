#include "StdAfx.h"  // PagePersFiles.cpp -- the "Page PersFiles" menu page (id 0x14000000, 0x465840-0x465b30).
// TU and class names reconstructed.  Image: sh3.exe.
// A static text page reached from the logs page (escape / back return there); nothing in this TU
// fills its text buffer, so the content comes from the menu layout.
#include "PagesE_ext.h"   // not PagesD_ext.h: its <math.h> after the PCH compiles the PCH operators first (TU_MAP "PCH users, 2026-11-10")
#include "PagePersFiles.h"


// FUNCTION: SH3 0x00465840
CPagePersFiles::CPagePersFiles(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x14000000)
{
    m_escPage = 0x06000000;
    m_closeOnFadeOut = true;
    m_textBuf[0] = 0;
}

// FUNCTION: SH3 0x00465890
void CPagePersFiles::SaveScrollOrigin()
{
    m_108 = FindByID(0x14000008, NULL, false);
    m_text = FindByID(0x14000002, NULL, false);
    m_text->m_text = m_textBuf;
    m_110 = FindByID(0x14000003, NULL, false);
    m_114 = FindByID(0x14000004, NULL, false);
    m_114->m_state = 0;
    for (int i = 0; i < 2; i++)
        m_518[i] = FindByID(0x14000000 + i, NULL, false);
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00465930
int CPagePersFiles::Message(int msg, unsigned int id, unsigned int p)
{
    TraceMenuMessage("PersFilesMenu", msg, id, p);
    switch (msg) {
    case 0xaaaa0002:
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            if (id - 0x14000001 == 0) {
                m_114->m_state = 0;
            } else if (id - 0x14000003 == 0) {
                m_114->m_state = 1;
                float x, y;
                m_110->GetAbsPos(&x, &y);
                m_114->MoveTo(x - 2.0f, y + 2.0f, m_110->m_w + 4.0f, m_110->m_h + 4.0f, 0);
            }
        }
        break;
    case 0xaaaa0004:
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            if (id - 0x14000003 == 0)
                Open(0x6000000, 0);
        }
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

// FUNCTION: SH3 0x00465a90
void CPagePersFiles::ResetAlpha()
{
    MenuPage::ResetAlpha();
    g_pGame->m_7a0 = 0x14000000;
    (*(MenuItem**)((char*)g_pGame->m_children->sRuntimeInstance::FindByID(0x62000000, 0, 0) + 0x108))->m_state = 0;
    Show(true, 0.2f, true);
}

// Scalar deleting destructor:
// FUNCTION: SH3 0x00465af0 CPagePersFiles::`scalar deleting destructor'

// Identical to the Logs page's Refresh (ICF kept 0x456e50).
// FUNCTION: SH3 0x00456e50
void CPagePersFiles::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.2f, true);
}
