// PageCaptainLog.cpp -- the "Page captain log" menu page (id 0x35000000): the patrol log
// (paged text with an edit line for the captain's own entries).
// TU name reconstructed; code 0x475e00-0x4766e0, .rdata 0x5245e8-0x524697.
// Back is the ICF-folded copy at 0x477500 (PageRadioMessages.cpp).  Image: sh3.exe.
// In game it shows the running mission's log; from the menus (patrol report / load page) the
// saved Log_<patrol>.cfg of patrol CCareer::m_selPatrol.  Buttons: 0x35000002 first page,
// 0x35000003 previous, 0x35000004 next, 0x35000005 last, 0x35000006 opens the edit line (up to
// 0x3f6 characters; OK 0x35010003 adds it with the current game date, 0x35010004 cancels).
#include "PagesF_ext.h"
#include "../../Mission/MisUnitsConfig.h"   // CMisUnitsConfig::m_log0
#include "../../Stability/Stability.h"
class CPageCaptainLog : public MenuPage {
public:
    CPageCaptainLog(MenuItem* parent, const char* name);
    virtual ~CPageCaptainLog() {}
    virtual intptr_t Message(int msg, uintptr_t a, uintptr_t b);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual void OnOpen();
    virtual void OnClose();
    virtual void Back();

    int m_pages;                    // +0x108
    int m_curPage;                  // +0x10c
    int m_page;                     // +0x110
    MenuItem* m_prevButton;         // +0x114  0x35000001
    MenuItem* m_nextButton;         // +0x118  0x35000002
    MenuItem* m_nextPageButton;     // +0x11c  0x35000004
    MenuItem* m_prevPageButton;     // +0x120  0x35000003
    MenuItem* m_lastPageButton;     // +0x124  0x35000005
    MenuItem* m_editButton;         // +0x128  0x35000006
    MenuEditBox* m_edit;            // +0x12c  0x35010002
    MenuItem* m_editGroup;          // +0x130  0x35010000
    MenuItem* m_textItem;           // +0x134  0x35000007
    CLogText* m_log;                // +0x138  the first entry of the log shown
    int m_unused_13c;               // +0x13c  set to 0 by the ctor and Refresh, never read
    int m_shownPage;                // +0x140
    MenuItem* m_backButton;         // +0x144  0x3500001c
    MenuItem* m_backHighlight;      // +0x148  0x3500001d
    char m_pageText[0x24ca - 0x14c];        // +0x14c
    char m_editText[0x28cc - 0x24ca];       // +0x24ca
};

// FUNCTION: SH3 0x00475e00
CPageCaptainLog::CPageCaptainLog(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x35000000)
{
    STAB_DO(m_page = 0)   // A3-G1-07 (A): the next line copies m_page before anything stored it
    m_pages = m_curPage = m_page;
    m_editButton = 0;
    m_lastPageButton = 0;
    m_prevPageButton = 0;
    m_nextPageButton = 0;
    m_nextButton = 0;
    m_edit = 0;
    m_editGroup = 0;
    m_prevButton = 0;
    m_textItem = 0;
    m_log = 0;
    m_shownPage = 0;
    m_unused_13c = 0;
    m_pageText[0] = 0;
    m_editText[0] = 0;
}

// FUNCTION: SH3 0x00475ea0
void CPageCaptainLog::SaveScrollOrigin()
{
    m_prevButton = FindByID(0x35000001, 0, false);
    m_nextButton = FindByID(0x35000002, 0, false);
    m_prevPageButton = FindByID(0x35000003, 0, false);
    m_nextPageButton = FindByID(0x35000004, 0, false);
    m_lastPageButton = FindByID(0x35000005, 0, false);
    m_editButton = FindByID(0x35000006, 0, false);
    m_edit = (MenuEditBox*)FindByID(0x35010002, 0, false);
    m_editGroup = FindByID(0x35010000, 0, false);
    m_textItem = FindByID(0x35000007, 0, false);
    m_pageText[0] = 0;
    m_textItem->m_text = 0;
    m_editText[0] = 0;
    m_edit->SetText(m_editText);
    STAB_DO(m_edit->SetMaxLength(0x3f6)) STAB_ORIG(m_edit->m_maxLen = 0x3f6)   // UI-09: the buffer grows with the length (the menu ini may have allocated TextMaxLen + 1 bytes)
    m_edit->m_unused_110 = false;
    m_page = 0;
    m_backButton = FindByID(0x3500001c, 0, false);
    m_backHighlight = FindByID(0x3500001d, 0, false);
    m_backHighlight->m_state = 0;
    m_unused_13c = 0;
    m_escPage = 0x8000000;
    m_closeOnFadeOut = true;
}

extern char g_PlayerName[];             // 0x5f5f60
void InitLogText(int* stamp, int value, int* page, CLogText* list, MenuItem* item, char* buffer,
                 int* pages);                                                           // 0x449a20
// The career log is CGameInfo::m_log (+0x1d9b18); the mission log is at CGameSim::m_units +0x27b8.
inline CLogbook* MissionLogCL() { return &g_pGame->m_sim->m_units->m_log0; }

// Loads the mission log (in game) or the career log (Log_%d.cfg) and lays out its first page.
// FUNCTION: SH3 0x00475ff0
void CPageCaptainLog::ResetAlpha()
{
    MenuPage::ResetAlpha();
    Show(true, 0.1f, true);
    if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive()) {
        SendGameMessage(0x3f000000, 0xaaaa1001, 8, 0xff, 0);
        m_log = (CLogText*)MissionLogCL()->m_pFirst;
        m_shownPage = MissionLogCL()->m_nCount;
        m_editGroup->m_state = 0;
        m_editButton->m_state = 0;
    } else {
        g_pGame->m_sim->m_gameInfo->m_log.Clear();
        g_pGame->m_sim->m_gameInfo->GetCurrentCareer();
        if (g_pGame->m_sim->m_gameInfo->m_log.m_nCount == 0) {
            char path[0x100];
            STAB_DO(char big[0x400]; sprintf(big, "%s\\data\\cfg\\Careers\\%s\\Log_%d.cfg", GetUserPath(), g_PlayerName, g_pGame->m_sim->m_gameInfo->m_selPatrol); g_pGame->m_sim->m_gameInfo->m_log.Load(big, true)) STAB_ORIG(sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Log_%d.cfg", GetUserPath(), g_PlayerName,
                    g_pGame->m_sim->m_gameInfo->m_selPatrol))   // SH3A-18: the path built in 0x400 bytes (user path + player name overflowed 0x100)
            STAB_ORIG(g_pGame->m_sim->m_gameInfo->m_log.Load(path, true))
        }
        m_log = (CLogText*)g_pGame->m_sim->m_gameInfo->m_log.m_pFirst;
        m_shownPage = g_pGame->m_sim->m_gameInfo->m_log.m_nCount;
        m_editGroup->m_state = 0;
        m_editButton->m_state = 0;
    }
    m_backHighlight->m_state = 0;
    InitLogText(&m_page, m_shownPage, &m_curPage, m_log, m_textItem, m_pageText, &m_pages);
    m_state = 1;
}

// FUNCTION: SH3 0x004761d0
void CPageCaptainLog::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.1f, true);
    m_state = 0;
    g_MenuInput.RestoreModal();
    if (SH3Commands::IsContextActive("Edit"))
        SH3Commands::PopContext();
}

// FUNCTION: SH3 0x00476220
void CPageCaptainLog::OnOpen()
{
    m_backButton->m_state = 0;
    m_backHighlight->m_state = 0;
    m_escPage = 0;
}

// FUNCTION: SH3 0x00476250
void CPageCaptainLog::OnClose()
{
    m_escPage = 0x8000000;
    m_backButton->m_state = 1;
    m_backHighlight->m_state = 1;
}

// FUNCTION: SH3 0x00476280
void CPageCaptainLog::Action(float dt)
{
    if (m_state != 1)
        return;
    if (m_page != m_shownPage) {
        LayoutLogText(m_log, m_textItem, &m_page, m_shownPage, m_pageText);
        CountLogPages(&m_pages, m_log, m_textItem);
    }
    if (m_editGroup->m_state == 1) {
        m_edit->m_editing = true;
        g_MenuInput.SetModal(m_edit);
    }
    MenuPage::Action(dt);
}

// FUNCTION: SH3 0x00476320
void CPageCaptainLog::Draw(void* cam)
{
    if (m_state == 1) {
        MenuGroup::Draw(cam);
        DrawLogText(cam, m_curPage, m_pages, m_textItem, m_log, m_pageText);
    }
}

// FUNCTION: SH3 0x00476370 CPageCaptainLog::`scalar deleting destructor'

void GetDateTimeFromSystemTime(_SYSTEMTIME* st, long* date, long* time);   // SimData.dll (jump thunk)

// The page buttons, the edit line for a log entry of the captain's own (OK: added to the
// mission log with the current game date) and the back button's highlight.
// FUNCTION: SH3 0x004763b0
intptr_t CPageCaptainLog::Message(int msg, uintptr_t a, uintptr_t b)
{
    switch (msg) {
    case 0xaaaa0009:
        if (a == 0x35010002)
            m_edit->m_editing = true;
        break;
    case 0xaaaa0004:
        switch (a) {
        case 0x35000002:
            m_curPage = 0;
            break;
        case 0x35000003:
            if (m_curPage > 0)
                m_curPage--;
            break;
        case 0x35000004:
            if (m_curPage < m_pages - 1)
                m_curPage++;
            break;
        case 0x35000005:
            m_curPage = m_pages - 1;
            break;
        case 0x35000006:
            m_editGroup->m_state = 1;
            if (!SH3Commands::IsContextActive("Edit"))
                EnterContext("Edit");
            m_editText[0] = 0;
            break;
        case 0x3500001c:
            Open(m_escPage, 0);
            break;
        case 0x35010003: {
            long date, time;
            char when[0x200];
            GetDateTimeFromSystemTime(&g_pGame->m_sim->m_time, &date, &time);
            FormatDateTime(date, time, when);
            MissionLogCL()->AddEntry((CLogEntry*)new CLogText(m_editText, when, 0, date, time, 0));
        }
            m_editText[0] = 0;
            m_editGroup->m_state = 0;
            if (SH3Commands::IsContextActive("Edit"))
                SH3Commands::PopContext();
            g_MenuInput.RestoreModal();
            break;
        case 0x35010004:
            m_editText[0] = 0;
            m_editGroup->m_state = 0;
            if (SH3Commands::IsContextActive("Edit"))
                SH3Commands::PopContext();
            g_MenuInput.RestoreModal();
            break;
        }
        break;
    case 0xaaaa0002:
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            if (a - 0x35000001 == 0) {
                m_backHighlight->m_state = 0;
            } else if (a - 0x3500001c == 0) {
                float x, y;
                m_backHighlight->m_state = 1;
                m_backButton->GetAbsPos(&x, &y);
                m_backHighlight->MoveTo(x - 2.0f, y + 2.0f, m_backButton->m_w + 4.0f, m_backButton->m_h + 4.0f, 0);
            }
        }
        break;
    }
    return MenuPage::Message(msg, a, b);
}

// ICF-folded into 0x477500 (annotated in PageRadioMessages.cpp).
void CPageCaptainLog::Back()
{
    MenuPage::Back();
}
ENG_X64(MenuItem* CPageCaptainLog_New(MenuItem* parent, const char* name) { return new(__FILE__, __LINE__) CPageCaptainLog(parent, name); })   // D11: the x64 factory (MenuPages.h)
