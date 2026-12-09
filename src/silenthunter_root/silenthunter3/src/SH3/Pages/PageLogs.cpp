#include "StdAfx.h"  // PageLogs.cpp -- the "Page Logs" menu page (id 0x06000000, 0x456910-0x457030).
// TU and class names reconstructed.  0x456eb0-0x457024 are inline members of three small
// sAutoList-derived list classes (vtables 0x522044/0x522058/0x52206c) from a header that the
// uboat page TU uses too; they are not reconstructed yet.  Image: sh3.exe.
// The career logs hub (from the career menu): patrol reports (0x06000001, -> "Page PatrolHist"),
// career summary (0x06000002, -> "Page CareerHist"), awards (0x06000003), U-boat aces
// (0x06000004), crew files (0x06000005, the barracks in display mode, m_1fea64 = true) and
// transfer request (0x06000006, -> "Page Transfer").  Awards, crew files and transfer are
// disabled before the first patrol (CCareer::m_base == -1).
#include "PagesE_ext.h"   // not PagesD_ext.h: its <math.h> after the PCH compiles the PCH operators first (TU_MAP "PCH users, 2026-11-10")
#include "PageLogs.h"


// FUNCTION: SH3 0x00456910
CPageLogs::CPageLogs(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x06000000)
{
    m_escPage = 0x04000000;
    m_closeOnFadeOut = true;
}

// FUNCTION: SH3 0x00456960
void CPageLogs::SaveScrollOrigin()
{
    for (int i = 0; i < 6; i++) {
        m_buttons[i] = (MenuControl*)FindByID(0x06000001 + i, NULL, false);
        *(int*)((char*)m_buttons[i] + 0x100) = -1;
    }
    m_120 = FindByID(0x06000008, NULL, false);
    m_124 = FindByID(0x06000007, NULL, false);
    m_128 = FindByID(0x0600000a, NULL, false);
    m_128->m_state = 0;
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x004569f0
int CPageLogs::Message(int msg, unsigned int id, unsigned int p)
{
    TraceMenuMessage("LogsMenu", msg, id, p);
    switch (msg) {
    case 0xaaaa0002:
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            int i = id - 0x6000001;
            if (i >= 0 && i < 6) {
                ((MenuStatBmpArray*)m_buttons[i])->m_current = 0;
                int j;
                for (j = 0; j < i; j++)
                    ((MenuStatBmpArray*)m_buttons[j])->m_current = -1;
                for (j = i + 1; j < 6; j++)
                    ((MenuStatBmpArray*)m_buttons[j])->m_current = -1;
                m_128->m_state = 0;
            } else if (id - 0x6000009 == 0) {
                ((MenuStatBmpArray*)m_buttons[0])->m_current = -1;
                ((MenuStatBmpArray*)m_buttons[1])->m_current = -1;
                ((MenuStatBmpArray*)m_buttons[2])->m_current = -1;
                ((MenuStatBmpArray*)m_buttons[3])->m_current = -1;
                ((MenuStatBmpArray*)m_buttons[4])->m_current = -1;
                ((MenuStatBmpArray*)m_buttons[5])->m_current = -1;
                m_128->m_state = 0;
            } else if (id - 0x6000007 == 0) {
                m_128->m_state = 1;
                float x, y;
                m_124->GetAbsPos(&x, &y);
                m_128->MoveTo(x - 2.0f, y + 2.0f, m_124->m_w + 4.0f, m_124->m_h + 4.0f, 0);
            }
        }
        break;
    case 0xaaaa0004:
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            switch (id) {
            case 0x6000001:
                Open(0x8000000, 0);
                break;
            case 0x6000002:
                Open(0x9000000, 0);
                break;
            case 0x6000003:
                ((MenuPage*)GetGameObject(0x12000000))->m_escPage = 0x6000000;
                Open(0x12000000, 0);
                break;
            case 0x6000004:
                Open(0x13000000, 0);
                break;
            case 0x6000005:
                g_pGame->m_sim->m_gameInfo->m_1fea64 = true;
                ((MenuPage*)GetGameObject(0x67000000))->m_escPage = 0x6000000;
                Open(0x67000000, 0);
                break;
            case 0x6000006:
                Open(0x15000000, 0);
                break;
            default:
                if (id - 0x6000007 == 0)
                    Open(0x4000000, 0);
                break;
            }
        }
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

// FUNCTION: SH3 0x00456d80
void CPageLogs::ResetAlpha()
{
    MenuPage::ResetAlpha();
    g_pGame->m_7a0 = 0x06000000;
    (*(MenuItem**)((char*)g_pGame->m_children->sRuntimeInstance::FindByID(0x62000000, 0, 0) + 0x108))->m_state = 0;
    if (*(int*)((char*)g_pGame->m_sim->m_gameInfo + 0x1d9e4c) == -1) {
        m_buttons[2]->m_focusable = 0;
        m_buttons[4]->m_focusable = 0;
        m_buttons[5]->m_focusable = 0;
    } else {
        m_buttons[2]->m_focusable = 1;
        m_buttons[4]->m_focusable = 1;
        m_buttons[5]->m_focusable = 1;
    }
    Show(true, 0.2f, true);
}

// Identical in the Logs, Awards, UboatAces and PersFiles pages (ICF).
// FUNCTION: SH3 0x00456e50
void CPageLogs::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.2f, true);
}

// Scalar deleting destructor:
// FUNCTION: SH3 0x00456e70 CPageLogs::`scalar deleting destructor'
