#include "StdAfx.h"  // PageSetPlayerName.cpp -- "Page SetPlayerName" (id 0x65000000).
// TU name reconstructed; code 0x452550-~0x4532cf, .rdata 0x521a28-0x521b5f.  Image: sh3.exe.
// The first career page: the captain's name (edit box, up to 17 characters of s_charset) and the
// list of existing careers, one per folder under <user>/data/Cfg/Careers.  OK (0x65000003) selects
// or creates the career of that name and opens "Page career new"; 0x65000005 deletes the selected
// career's files and folder after confirmation.
// MenuListBox's noinline item getter (menucontrols.h) is emitted in this object, before ??_G:
// FUNCTION: SH3 0x004529c0 MenuListBox::GetItem
#include <direct.h>
#include <io.h>
#include "PageSetPlayerName.h"
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_LW(v)                           v
#endif
#include "PageFore.h"   // CPageFore (0x62000000): m_title, m_scroll
#include "../../Stability/Stability.h"   // (in front of #line 12: no line moves)
#line 12
static const char s_charset[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZzyxwvutsrqponmlkjihgfedcba0123456789 _-" "\xc4\xd6\xdc\xc0\xc1\xc2\xc8\xc9\xca\xcb\xce\xcf\xd4\xd9\xdb\xc7" "\xe4\xf6\xfc\xe0\xe1\xe2\xe8\xe9\xea\xeb\xee\xef\xf4\xf9\xfb\xe7\xdf";   // our name: the edit box charset, first in this object's .rdata (0x521a28, before the vftables)
// FUNCTION: SH3 0x00452550
CPageSetPlayerName::CPageSetPlayerName(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x65000000)
{
    m_closeOnFadeOut = true;
    m_escPage = 0x63000000;
    if (g_5449b4)
        return;
    m_name = (MenuEditBox*)CreateMenuEditBox(this, 0x65000002, "");
    m_name->MoveTo(102.0f, 420.0f, 250.0f, 40.0f, 0);
    m_name->m_state = 0;
    m_name->m_focusable = 0;
    m_10c = (MenuButton*)CreateMenuButton(this, 0x65000003, 0xc);
    m_10c->MoveTo(206.0f, 390.0f, 64.0f, 64.0f, 0);
    m_10c->m_state = 0;
    m_110 = (MenuButton*)CreateMenuButtonB(this, 0x65000001, 0xce);
    m_110->MoveTo(88.0f, 450.0f, 500.0f, 40.0f, 0);
}

// FUNCTION: SH3 0x00452670
void CPageSetPlayerName::SaveScrollOrigin()
{
    m_name = (MenuEditBox*)FindByID(0x65000002, 0, 0);
    m_name->SetText(g_PlayerName);
    m_name->m_100 = (int)s_charset;


    MenuItem::SetFocus(m_name, true);
    m_name->m_110 = false;
    m_name->m_maxLen = 0x11;
    m_back = FindByID(0x6500001c, 0, 0);
    m_highlight = FindByID(0x6500001d, 0, 0);
    m_highlight->m_state = 0;
    m_10c = (MenuButton*)FindByID(0x65000003, 0, 0);
    m_110 = (MenuButton*)FindByID(0x65000001, 0, 0);
    m_110->m_124 = 13;
    for (int i = 0; i < 2; i++) {
        m_118[i] = (MenuButton*)FindByID(0x65000004 + i, 0, 0);
        m_118[i]->m_124 = 13;
        m_118[i]->m_state = 0;
    }
    m_list = (MenuListBox*)FindByID(0x6500000a, 0, 0);
    m_124 = (MenuButton*)FindByID(0x6500000c, 0, 0);
    m_124->m_124 = 13;
    m_14ec = FindByID(0x65000006, 0, 0);
    LinkMenuItemsV(3, true, m_10c, m_118[1], m_back);
    MenuGroup::SaveScrollOrigin();
}

// Lists the career folders (the current player first); returns their number.
// FUNCTION: SH3 0x004527f0
int CPageSetPlayerName::ListCareers()
{
    char cwd[0x104];            // SH3B-15: MAX_PATH, the size getcwd is told (the original declared 0x100: a 256..259 character cwd ran 4 bytes past it; its frame was 0x624)
    char path[0x400];
    _finddata_t fd;
    int n = 0;
    getcwd(cwd, 0x104);
    sprintf(path, "%s/data/Cfg/Careers", GetUserPath());
    if (_chdir(path) == -1) {
        _mkdir(path);
        _chdir(path);
    }
    int failed = chdir(path);   // chdir/_chdir: two import symbols (only the _chdir pair is cached in esi)
    if (g_PlayerName[0]) {
        strcpy(m_names[n++], g_PlayerName);
        // n++ inside the index (both copies) keeps n in ebx, this spilled (original)
    }
    long h = _findfirst("*", &fd);
    if (h == -1) {
        _findclose(h);
        STAB_DO(if (!failed) chdir(cwd))   // SH3B-15: the cwd is restored on this exit too
        return 0;
    }
    do {
        if (strcmp(fd.name, ".") && strcmp(fd.name, "..") && (fd.attrib & _A_SUBDIR)
            && strcmpi(g_PlayerName, fd.name)) {
            STAB_DO(if (n >= 100 || strlen(fd.name) >= 0x31) continue) strcpy(m_names[n++], fd.name);   // SH3B-14: m_names[100][0x32]; longer names cannot be careers (g_PlayerName 0x31)

        }
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
    if (!failed)
        chdir(cwd);
    for (int i = 0; i < n; i++)
        m_list->AddItem(m_names[i]);
    return n;
}

// FUNCTION: SH3 0x004529e0 CPageSetPlayerName::`scalar deleting destructor'

// Folded (ICF) with CPageSettingsMenu::Refresh (0x451f30).
void CPageSetPlayerName::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.1f, true);
}

#include "PageMessage.h"

// The CGameInfo methods called below (DeleteCareerFiles 0x4e2350, DeleteCareersCfg 0x4e24a0,
// RemovePlayerFolder 0x4e24e0, FindCareerSlot 0x4f8b90, NewCareerSlot 0x4f8d70) are declared
// in ../GameShared.h (game/gameinfo.h names).
//
//
//
//
//
//
//
//
//
extern int g_nbCareer;                      // 0x5fd920 (game/gameinfo.cpp)

// OK: trailing spaces are cut and an empty or all-space name is refused (string 0x6c2).  The
// career slot of the name is looked up; a new name gets a new slot with experience 0, rank 10
// and no E01 equipment; then the player's Patrols / Careers files are re-read.
// FUNCTION: SH3 0x00452a20
// The career is spelled g_pGame->m_sim->m_gameInfo throughout (the member chain, not the CareerC() cast helper);
// the helper's cast IL in the m_curCareer == -1 block flips the strcpy(m_oldName, g_PlayerName) store to [eax+edx].
int CPageSetPlayerName::Message(int msg, unsigned int id, unsigned int p)
{
    TraceMenuMessage("SetPlayerName", msg, id, p);
    switch (msg) {
    case 0xaaaa0004:
        switch (id) {
        case 0x65000003: {
            strcpy(m_oldName, m_name->m_text);
            if (m_oldName[0] == 0)
                break;
            int len;
            for (len = strlen(m_oldName); len && m_oldName[len - 1] == ' '; len--)
                ;
            m_oldName[len] = 0;
            if (strlen(m_oldName) != 0) {
            int spaces = 0;
            for (int i = 0; i < (int)strlen(m_oldName); i++)
                if (m_oldName[i] == ' ')
                    spaces++;
            if (spaces == (int)strlen(m_oldName)) {
                MenuItem::SetFocus(m_name, true);
                g_pMessageBox->ShowOK(0, g_MenuStrings.GetString(0x6c2));
                break;
            }
            strcpy(g_PlayerName, m_oldName);
            g_pGame->m_sim->m_gameInfo->LoadAcademyResults();
            g_pGame->m_sim->m_gameInfo->FindCareerSlot(&g_pGame->m_sim->m_gameInfo->m_curCareer);
            if (g_pGame->m_sim->m_gameInfo->m_curCareer == g_nbCareer && g_nbCareer != 0) {
                g_pGame->m_sim->m_gameInfo->NewCareerSlot(&g_pGame->m_sim->m_gameInfo->m_curCareer);
                g_playerExperience = 0;
                g_PlayerRank = 10;
                strcpy(g_pGame->m_sim->m_gameInfo->m_e0[0], "NULL");
            }
            if (g_pGame->m_sim->m_gameInfo->m_curCareer == -1) {
                g_pGame->m_sim->m_gameInfo->m_curCareer = 0;
                g_nbCareer = 1;
                g_pGame->m_sim->m_gameInfo->m_curPatrol = 0;
                g_pGame->m_sim->m_gameInfo->m_281838 = true;
                g_playerExperience = 0;
                g_PlayerRank = 10;
                strcpy(g_pGame->m_sim->m_gameInfo->m_e0[0], "NULL");
            }
            Open(0x3000000, 0);
            g_pGame->m_sim->m_gameInfo->ReInitPatrolsFile(g_PlayerName);
            g_pGame->m_sim->m_gameInfo->ReInitCareerFile(g_PlayerName);
            g_pGame->m_sim->m_gameInfo->GetSavedFilesPerPatrol(g_pGame->m_sim->m_gameInfo->m_curPatrol);
            SetCurrentPlayer(g_PlayerName);
            } else {
                MenuItem::SetFocus(m_name, true);
                g_pMessageBox->ShowOK(0, g_MenuStrings.GetString(0x6c2));
            }
            break;
        }
        case 0x65000005:
            if (m_list->m_numItems != 0 && m_list->m_sel != -1) {
                if (g_pMessageBox->Ask(0, g_MenuStrings.GetString(0x7a9), 1) == 1)
                    return MenuPage::Message(msg, id, p);
                strcpy(m_oldName, g_PlayerName);
                strcpy(g_PlayerName, m_list->GetItem(m_list->m_sel));
                g_pGame->m_sim->m_gameInfo->DeleteCareerFiles(true);
                g_pGame->m_sim->m_gameInfo->DeleteCareersCfg();
                g_pGame->m_sim->m_gameInfo->RemovePlayerFolder();
                m_list->RemoveItem(m_list->m_sel);
                m_list->m_sel = 0;
                strcpy(g_PlayerName, m_list->GetItem(0));
                m_name->SetText(m_list->GetItem(0));
                g_nbCareer--;
            } else {
                g_pMessageBox->ShowOK(0, g_MenuStrings.GetString(0x9e));
            }
            break;
        case 0x6500001c:
            Open(0x63000000, 0);
            break;
        }
        break;
    case 0xaaaa000e:
        if (id - 0x6500000a == 0) {
            strcpy(m_oldName, m_list->GetItem(m_list->m_sel));
            int rank = g_PlayerRank + 0xa0;
            sprintf(m_title, "%s: %s", g_MenuStrings.GetString(rank), m_oldName);
            m_14ec->MenuText::SetText(m_title);
            strcpy(g_PlayerName, m_oldName);
            m_name->SetText(m_oldName);
        }
        break;
    case 0xaaaa0008:
        if (id == 0x65000002)
            m_nameEdited = true;
        break;
    case 0xaaaa0009:
        if (id == 0x65000002 && m_nameEdited) {
            char text[0x20];
            strcpy(text, m_name->m_text);
            if (strlen(text) == 0) {
                MenuItem::SetFocus(m_name, true);
                g_pMessageBox->ShowOK(0, g_MenuStrings.GetString(0x6c2));
                m_list->m_sel = -1;
                break;
            }
            int spaces = 0;
            for (int i = 0; i < (int)strlen(text); i++)
                if (text[i] == ' ')
                    spaces++;
            if (spaces == (int)strlen(text)) {
                MenuItem::SetFocus(m_name, true);
                g_pMessageBox->ShowOK(0, g_MenuStrings.GetString(0x6c2));
                break;
            }
            m_nameEdited = false;
        }
        break;
    case 0xaaaa0002:
        if (id - 0x6500001c == 0) {
            float x, y;
            m_highlight->m_state = 1;
            m_back->GetAbsPos(&x, &y);
            m_highlight->MoveTo(x - 2.0f, y + 2.0f, m_back->m_w + 4.0f, m_back->m_h + 4.0f, 0);
        } else if (id - 0x65000020 == 0) {
            m_highlight->m_state = 0;
        }
        break;
    }
    return MenuPage::Message(msg, id, p);
}

// ResetAlpha 0x453150-0x4532ca (the rest of this object's .text up to 0x4532d0). The title-bar width
// is one expression with the font read for each GetTextWidth call (its first result is then a spilled
// temp), and the 0x10c store comes before the title read, so 0 is cached in ebp until t takes it, as
// in sh3.exe (the same block as CPageSettings::ResetAlpha 0x453940, CPageCareerNew 0x450de0 and
// SHOW_GAME_TITLE in PagesE_ext.h).
// FUNCTION: SH3 0x00453150
void CPageSetPlayerName::ResetAlpha()
{
    MenuPage::ResetAlpha();
    MenuPage* game = (MenuPage*)FindGameObjectL(0x62000000);
    MenuItem** gameTitle = &((CPageFore*)game)->m_title;
    (*gameTitle)->MoveTo(MOD_LW(1024.0f), 50.0f, 0, 32.0f, 0);   // (modernization build: the layout's right edge)
    (*gameTitle)->m_state = 1;
    m_highlight->m_state = 0;
    ((CPageFore*)game)->m_scroll = 0;
    MenuItem* t = *gameTitle;
    float w = (float)(t->m_font->GetTextWidth(t->m_text, 1.0f)
                      - t->m_font->GetTextWidth(t->m_text + 1, 1.0f));
    (*gameTitle)->MoveTo(MOD_LW(1024.0f) - w, 50.0f, w, 32.0f, 0.16f);
    int rank = g_PlayerRank + 0xa0;
    sprintf(m_title, "%s: %s", g_MenuStrings.GetString(rank), g_PlayerName);
    m_14ec->MenuText::SetText(m_title);
    m_name->SetText(g_PlayerName);
    m_list->Clear();
    m_list->m_sel = 0;
    ListCareers();
    m_118[1]->m_state = 1;
    m_nameEdited = true;
    Show(true, 0.1f, true);
}

