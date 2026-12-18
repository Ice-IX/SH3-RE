#include "StdAfx.h"  // PageNetSessionSettings.cpp -- the "Page net session settings" menu page (id 0x57000000).
// TU name reconstructed; code 0x486eb0-0x48734f, .rdata 0x525a88-0x525b67.  Part of sh3.exe.
#include "PagesG_ext.h"
#include "PageNetSessionSettings.h"
#include "../../Stability/Stability.h"
// Menu string ids of the list boxes' choices.
static const int s_offOn[2] = { 0xb, 0xa };
static const int s_sessionType[2] = { 0xbf5, 0xbf6 };
static const int s_visibility[2] = { 0xbf8, 0xbf7 };
static const int s_difficulty[4] = { 0x8fe, 0x8ff, 0x900, 0x901 }; static const char s_editDigits[] = "0123456789-+";   // our name: the edit box charset, a plain .rdata object after the tables (0x525ab0, before the vftables)
inline bool IsEditing(MenuEditBox* edit);   // defined after Action (end of the file)
// FUNCTION: SH3 0x00486eb0
CPageNetSessionSettings::CPageNetSessionSettings(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x57000000)
{
    m_defaultFocus = 0x57000023;
    m_escPage = 0x51000000;
    m_closeOnFadeOut = true;
}

// 0x57000019 restores the defaults (as the CNetSettings constructor), 0x5700001c back,
// 0x57000023 OK: on to the mission page of the chosen session type.
// FUNCTION: SH3 0x00486f00
intptr_t CPageNetSessionSettings::Message(int msg, uintptr_t a, uintptr_t b)
{
    if (msg == BUTTON_RELEASED) {
        switch (a) {
        case 0x57000019: {
            CNetSettings& net = g_pGame->m_net;
            net.m_sessionType = 0;
            net.m_password[0] = 0;
            strcpy(net.m_maxPlayers, "8");
            net.m_options[0] = 1;
            net.m_options[1] = 1;
            net.m_options[2] = 1;
            net.m_options[3] = 1;
            net.m_options[4] = 1;
            net.m_missionFile[0] = 0;
            net.LoadPort();
            break;
        }
        case 0x5700001c:
            Open(m_escPage, 0);
            break;
        case 0x57000023:
            Open(g_pGame->m_net.m_sessionType ? 0x59000000 : 0x58000000, 0);
            break;
        }
    }
    return MenuGroup::Message(msg, a, b);
}

// Binds the edit boxes and list boxes directly to the CNetSettings fields (the max-players box
// accepts only s_editDigits).
// FUNCTION: SH3 0x00487020
void CPageNetSessionSettings::SaveScrollOrigin()
{
    CNetSettings* net = &g_pGame->m_net;
    STAB_DO(if (MenuEditBox* t = (MenuEditBox*)FindByID(0x57000005, 0, 0)) t->m_charset = (intptr_t)s_editDigits) STAB_ORIG(((MenuEditBox*)FindByID(0x57000005, 0, 0))->m_charset = (intptr_t)s_editDigits)   // GB-15 (the same ids are tested below)
    MenuEditBox* edit = (MenuEditBox*)FindByID(0x57000002, 0, 0);
    if (edit)
        edit->SetBuffer(net->m_serverName, 0x21);
    MenuListBox* list = (MenuListBox*)FindByID(0x57000018, 0, 0);
    if (list)
        new CListBinder((MenuHorizListBox*)list, s_sessionType, 2, &net->m_sessionType);
    edit = (MenuEditBox*)FindByID(0x57000001, 0, 0);
    if (edit)
        edit->SetBuffer(net->m_password, 0x11);
    edit = (MenuEditBox*)FindByID(0x57000005, 0, 0);
    if (edit)
        edit->SetBuffer(net->m_maxPlayers, 3);
    list = (MenuListBox*)FindByID(0x5700000c, 0, 0);
    if (list)
        new CListBinder((MenuHorizListBox*)list, s_difficulty, 4, &net->m_options[0]);
    list = (MenuListBox*)FindByID(0x5700000e, 0, 0);
    if (list)
        new CListBinder((MenuHorizListBox*)list, s_visibility, 2, &net->m_options[1]);
    list = (MenuListBox*)FindByID(0x5700000f, 0, 0);
    if (list)
        new CListBinder((MenuHorizListBox*)list, s_offOn, 2, &net->m_options[2]);
    list = (MenuListBox*)FindByID(0x57000010, 0, 0);
    if (list)
        new CListBinder((MenuHorizListBox*)list, s_offOn, 2, &net->m_options[3]);
    list = (MenuListBox*)FindByID(0x57000011, 0, 0);
    if (list)
        new CListBinder((MenuHorizListBox*)list, s_offOn, 2, &net->m_options[4]);
    STAB_DO(if (MenuEditBox* t = (MenuEditBox*)FindByID(0x57000001, 0, 0)) t->m_password = true) STAB_ORIG(((MenuEditBox*)FindByID(0x57000001, 0, 0))->m_password = true)   // GB-15
    MenuGroup::SaveScrollOrigin();
}

// Page opened; "back" leads to the lobby the player came from (Ubi.com or LAN).
// FUNCTION: SH3 0x00487230
void CPageNetSessionSettings::ResetAlpha()
{
    m_escPage = GetSessionGame() ? 0x2c000000 : 0x51000000;
    MenuPage::ResetAlpha();
    Show(true, 0.001f, true);
}

// ICF-folded with CPageCareerHist::Refresh (0x48f060).
void CPageNetSessionSettings::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.001f, true);
}

// Once the max-players box is not being edited, its value is clamped to 1..8 (above 8 with
// error 5008).
// FUNCTION: SH3 0x004872b0
void CPageNetSessionSettings::Action(float dt)
{
    if (m_state != 1)
        return;
    MenuPage::Action(dt);
    MenuEditBox* edit = (MenuEditBox*)FindByID(0x57000005, 0, 0);
    if (!edit || IsEditing(edit))
        return;
    int n = atoi(g_pGame->m_net.m_maxPlayers);
    if (n < 1)
        strcpy(g_pGame->m_net.m_maxPlayers, "1");
    else if (n > 8) {
        ShowNetError(0x1390);
        sprintf(g_pGame->m_net.m_maxPlayers, "%d", 8);
    }
}

// FUNCTION: SH3 0x00486fe0 CPageNetSessionSettings::`scalar deleting destructor'

// The edit-box state read of Action.
inline bool IsEditing(MenuEditBox* edit) { return edit->m_editing; }
