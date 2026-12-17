// PageCareer.cpp -- "Page career" (id 0x69000000).
// TU name reconstructed; code 0x44dc50-0x44eaef, .rdata 0x5214a0-0x52158b.  Image: sh3.exe.
// The page shows the player's rank, name and renown over a tab bar: a first row of three tabs
// (0x69000001..3) and, under each, its own row of three sub-tabs (rows 1..3, ids 0x69000004..c);
// only the row belonging to the checked first-row tab is enabled.  Escape returns to "Page career
// main" (0x64000000).  Menu messages used in the page TUs (menubase MenuGroup::Message):
// 0xaaaa0002 focus received, 0xaaaa0003 button pressed, 0xaaaa0004 button released,
// 0xaaaa0005 check box toggled, 0xaaaa0007 radio / tab checked, 0xaaaa0008 edit box opened,
// 0xaaaa0009 edit box closed, 0xaaaa000c list box selection validated, 0xaaaa000e selection changed.
#include "PageCareer.h"
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_LW(v)                           v
#define MOD_LH(v)                           v
#endif

// Shows the boat picture group (0x27b50001 / 0x27c50001 / 0x69000030) only for the middle tab
// of the first row.
// FUNCTION: SH3 0x0044dc50
void CPageCareer::UpdateButtons()
{
    if (m_row != 0) {
        m_pBoatPicture->m_state = 0;
        m_pBoatIcon->m_state = 0;
        m_pBoatIconText->m_state = 0;
    } else {
        if (m_column != 0 && m_column == 1) {
            m_pBoatPicture->m_state = 1;
            m_pBoatIcon->m_state = 1;
            m_pBoatIconText->m_state = 1;
        } else {
            m_pBoatPicture->m_state = 0;
            m_pBoatIcon->m_state = 0;
            m_pBoatIconText->m_state = 0;
        }
    }
}

// Enables the sub-tab row of the checked first-row tab (m_row) and checks its tab in column
// m_column; the other two rows are disabled and unchecked.
// FUNCTION: SH3 0x0044dcc0
void CPageCareer::UpdateTabs()
{
    switch (m_row) {
    case 0:
        for (int i = 0; i < 3; i++) {
            m_tabs[1][i]->m_state = 1;
            m_tabs[2][i]->m_state = 0;
            m_tabs[3][i]->m_state = 0;
        }
        m_tabs[1][m_column]->Check();
        m_tabs[2][m_column]->UncheckGroup();
        m_tabs[3][m_column]->UncheckGroup();
        break;
    case 1:
        for (int i = 0; i < 3; i++) {
            m_tabs[1][i]->m_state = 0;
            m_tabs[2][i]->m_state = 1;
            m_tabs[3][i]->m_state = 0;
        }
        m_tabs[1][m_column]->UncheckGroup();
        m_tabs[2][m_column]->Check();
        m_tabs[3][m_column]->UncheckGroup();
        break;
    case 2:
        for (int i = 0; i < 3; i++) {
            m_tabs[1][i]->m_state = 0;
            m_tabs[2][i]->m_state = 0;
            m_tabs[3][i]->m_state = 1;
        }
        m_tabs[1][m_column]->UncheckGroup();
        m_tabs[2][m_column]->UncheckGroup();
        m_tabs[3][m_column]->Check();
        break;
    }
}

// FUNCTION: SH3 0x0044dee0
void CPageCareer::Refresh()
{
    MenuPage::Refresh();
    m_pBoatPicture->Show(false, 0, true);
    m_pBoatIcon->Show(false, 0, true);
    m_pBoatIconText->Show(false, 0, true);
    Show(false, 0.1f, true);
}

// Builds the controls in code (positions in the 1024 x 768 menu space) unless the menus were
// loaded from data/menu/menu_<w>_<h>.ini (g_bMenusFromIni, CGame::LoadMenus); SaveScrollOrigin then
// re-binds the members by item id.  (The same pattern recurs in every page constructor.)
// FUNCTION: SH3 0x0044df30
CPageCareer::CPageCareer(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x69000000)
{
    char file[0x100];
    m_escPage = 0x64000000;
    m_closeOnFadeOut = true;
    m_row = 0;
    m_column = 1;
    if (g_bMenusFromIni)
        return;
    int i;
    for (i = 0; i < 3; i++) {
        m_tabs[0][i] = CreateMenuTabRadio(this, 0x69000001 + i, 14 + i, 0x740100e0);
        m_tabs[0][i]->m_frame = 3;
        m_tabs[0][i]->MoveTo((float)(10 + i * 165), 730.0f, 181.0f, 19.0f, 0);
    }
    m_tabs[0][0]->Check();
    LinkMenuItemsH(3, true, m_tabs[0][0], m_tabs[0][1], m_tabs[0][2]);
    for (i = 0; i < 3; i++) {
        m_tabs[1][i] = CreateMenuTabRadio(this, 0x69000004 + i, 17 + i, 0x740100e1);
        m_tabs[1][i]->m_frame = 3;
        m_tabs[1][i]->MoveTo((float)(10 + i * 165), 710.0f, 181.0f, 19.0f, 0);
    }
    m_tabs[1][1]->Check();
    LinkMenuItemsH(3, true, m_tabs[1][0], m_tabs[1][1], m_tabs[1][2]);
    for (i = 0; i < 3; i++) {
        m_tabs[2][i] = CreateMenuTabRadio(this, 0x69000007 + i, 20 + i, 0x740100e2);
        m_tabs[2][i]->m_frame = 3;
        m_tabs[2][i]->MoveTo((float)(10 + i * 165), 710.0f, 181.0f, 19.0f, 0);
        m_tabs[2][i]->m_state = 0;
    }
    LinkMenuItemsH(3, true, m_tabs[2][0], m_tabs[2][1], m_tabs[2][2]);
    for (i = 0; i < 3; i++) {
        m_tabs[3][i] = CreateMenuTabRadio(this, 0x6900000a + i, 23 + i, 0x740100e3);
        m_tabs[3][i]->m_frame = 3;
        m_tabs[3][i]->MoveTo((float)(10 + i * 165), 710.0f, 181.0f, 19.0f, 0);
        m_tabs[3][i]->m_state = 0;
    }
    LinkMenuItemsH(3, true, m_tabs[3][0], m_tabs[3][1], m_tabs[3][2]);
    LinkMenuItemsV(2, true, m_tabs[0][0], m_tabs[1][0]);
    LinkMenuItemsV(2, true, m_tabs[0][1], m_tabs[2][1]);
    LinkMenuItemsV(2, true, m_tabs[0][2], m_tabs[3][2]);

    m_pageName = CreateMenuTextID(this, 0x6900000e, 0xcd);
    m_pageName->MoveTo(836.0f, 757.0f, 185.0f, 32.0f, 0);
    ColorToQuat(0xe26522ff, *(Quat*)m_pageName->m_tint, true);
    m_name = CreateMenuText(this, 0x6900000f, "");
    m_name->MoveTo(0, 760.0f, 456.0f, 30.0f, 0);
    m_renown = CreateMenuTextB(this, 0x69000010, -1);
    m_renown->MoveTo(592.0f, 756.0f, 356.0f, 30.0f, 0);
    m_pUnderConstruction = CreateMenuTextID(this, 0x6900001f, 0x1c2);
    m_pUnderConstruction->MoveTo(50.0f, 450.0f, 300.0f, 30.0f, 0);

    m_pBoatPicture = new MenuStatBmpArray(this, NULL, 0x27b50001, 4, false, 0, 0, false, false, 0, 0, 0, true, false);
    m_pBoatPicture->MoveTo(405.0f, 418.0f, 512.0f, 138.0f, 0);
    for (i = 0; i < 4; i++) {
        sprintf(file, "DATA/Menu/Data/Damage/Typ7.tga");
        m_pBoatPicture->SetBitmapChecked(i, file, 1, 9, (unsigned int)-2, 0, 0, 1.0f, 0.5390625f);
    }
    m_pBoatPicture->m_current = 0;
    m_pBoatPicture->m_state = 1;
    m_pBoatIcon = new MenuStatBmpArray(this, NULL, 0x27c50001, 10, false, 0, 0, false, false, 0, 0, 0, true, false);
    m_pBoatIcon->MoveTo(400.0f, 412.0f, 64.0f, 32.0f, 0);
    for (i = 0; i < 10; i++) {
        sprintf(file, "DATA/Menu/Data/Sg00.tga");
        m_pBoatIcon->SetBitmapChecked(i, file, 1, 9, (unsigned int)-2, 0, 0, 1.0f, 1.0f);
    }
    m_pBoatIcon->m_current = 0;
    m_pBoatIcon->m_state = 1;
    m_pBoatIconText = CreateMenuTextA(this, 0x69000030, -1);
    m_pBoatIconText->MoveTo(340.0f, 402.0f, 50.0f, 20.0f, 0);
    m_pBoatIconText->MenuText::SetText(g_MenuStrings.GetString(0x20));

    m_back = new MenuStaticBmp(this, NULL, 0x69000035);
    m_back->MoveTo(0, MOD_LH(768.0f), MOD_LW(1024.0f), MOD_LH(768.0f), 0);   // (modernization build: the layout size)
    m_back->SetBitmap(0, "data\\menu\\data\\BLB00.tga", 0, 2, (unsigned int)-2, 0, 0, 1.0f, 1.0f);
}

// FUNCTION: SH3 0x0044e580 CPageCareer::`scalar deleting destructor'

// FUNCTION: SH3 0x0044e5c0
void CPageCareer::SaveScrollOrigin()
{
    int i;
    for (i = 0; i < 3; i++) {
        m_tabs[0][i] = (MenuRadio*)FindByID(0x69000001 + i, 0, 0);
        m_tabs[0][i]->m_frameB[0] = 4;
        m_tabs[0][i]->m_frameB[1] = 4;
        m_tabs[0][i]->m_frameB[2] = 4;
        m_tabs[0][i]->m_frameB[3] = 4;
        m_tabs[0][i]->m_group = 0x740100e0;
    }
    m_tabs[0][0]->Check();
    LinkMenuItemsH(3, true, m_tabs[0][0], m_tabs[0][1], m_tabs[0][2]);
    for (i = 0; i < 3; i++) {
        m_tabs[1][i] = (MenuRadio*)FindByID(0x69000004 + i, 0, 0);
        m_tabs[1][i]->m_frameB[0] = 4;
        m_tabs[1][i]->m_frameB[1] = 4;
        m_tabs[1][i]->m_frameB[2] = 4;
        m_tabs[1][i]->m_frameB[3] = 4;
        m_tabs[1][i]->m_group = 0x740100e1;
    }
    m_tabs[1][1]->Check();
    LinkMenuItemsH(3, true, m_tabs[1][0], m_tabs[1][1], m_tabs[1][2]);
    for (i = 0; i < 3; i++) {
        m_tabs[2][i] = (MenuRadio*)FindByID(0x69000007 + i, 0, 0);
        m_tabs[2][i]->m_state = 0;
        m_tabs[2][i]->m_frameB[0] = 4;
        m_tabs[2][i]->m_frameB[1] = 4;
        m_tabs[2][i]->m_frameB[2] = 4;
        m_tabs[2][i]->m_frameB[3] = 4;
        m_tabs[2][i]->m_group = 0x740100e2;
    }
    LinkMenuItemsH(3, true, m_tabs[2][0], m_tabs[2][1], m_tabs[2][2]);
    for (i = 0; i < 3; i++) {
        m_tabs[3][i] = (MenuRadio*)FindByID(0x6900000a + i, 0, 0);
        m_tabs[3][i]->m_state = 0;
        m_tabs[3][i]->m_frameB[0] = 4;
        m_tabs[3][i]->m_frameB[1] = 4;
        m_tabs[3][i]->m_frameB[2] = 4;
        m_tabs[3][i]->m_frameB[3] = 4;
        m_tabs[3][i]->m_group = 0x740100e3;
    }
    LinkMenuItemsH(3, true, m_tabs[3][0], m_tabs[3][1], m_tabs[3][2]);
    LinkMenuItemsV(2, true, m_tabs[0][0], m_tabs[1][0]);
    LinkMenuItemsV(2, true, m_tabs[0][1], m_tabs[2][1]);
    LinkMenuItemsV(2, true, m_tabs[0][2], m_tabs[3][2]);
    m_name = FindByID(0x6900000f, 0, 0);
    m_pageName = FindByID(0x6900000e, 0, 0);
    m_renown = FindByID(0x69000010, 0, 0);
    m_pUnderConstruction = FindByID(0x6900001f, 0, 0);
    m_pBoatPicture = (MenuStatBmpArray*)FindByID(0x27b50001, 0, 0);
    m_pBoatPicture->m_current = 0;
    m_pBoatIcon = (MenuStatBmpArray*)FindByID(0x27c50001, 0, 0);
    m_pBoatIcon->m_current = 0;
    m_pBoatIconText = FindByID(0x69000030, 0, 0);
    m_back = (MenuStaticBmp*)FindByID(0x69000035, 0, 0);
    MenuGroup::SaveScrollOrigin();
}

// A tab was checked: a first-row tab selects the row, any tab the column.
// FUNCTION: SH3 0x0044e8d0
int CPageCareer::Message(int msg, unsigned int id, unsigned int p)
{
    TraceMenuMessage("Career", msg, id, p);
    if (msg == 0xaaaa0007) {
        int tab = id - 0x69000001;
        m_defaultFocus = id;
        if (tab < 3)
            m_row = tab;
        m_column = tab % 3;
        UpdateTabs();
        UpdateButtons();
    }
    return MenuGroup::Message(msg, id, p);
}

// Per frame while active: "<rank>: <name>" (rank names are menu strings 0xa0 + rank) and the
// renown as a raw float.
// FUNCTION: SH3 0x0044e940
void CPageCareer::Action(float dt)
{
    if (m_state != 1)
        return;
    int rank = g_PlayerRank + 0xa0;
    sprintf(m_nameText, "%s: %s", g_MenuStrings.GetString(rank), g_PlayerName);
    m_name->MenuText::SetText(m_nameText);
    sprintf(m_renownText, "Renown: %f", g_PlayerRenown);
    m_renown->MenuText::SetText(m_renownText);
    if (m_row == 0 && m_column == 1)
        m_pUnderConstruction->m_state = 0;
    else
        m_pUnderConstruction->m_state = 1;
    MenuPage::Action(dt);
}

// FUNCTION: SH3 0x0044ea20
void CPageCareer::ResetAlpha()
{
    int rank = g_PlayerRank + 0xa0;
    sprintf(m_nameText, "%s: %s", g_MenuStrings.GetString(rank), g_PlayerName);
    m_name->MenuText::SetText(m_nameText);
    sprintf(m_renownText, "Renown: %f", g_PlayerRenown);
    m_renown->MenuText::SetText(m_renownText);
    ForeTitle(FindGameObjectC(0x62000000))->m_state = 0;
    UpdateButtons();
    MenuPage::ResetAlpha();
    Show(true, 0.1f, true);
}
