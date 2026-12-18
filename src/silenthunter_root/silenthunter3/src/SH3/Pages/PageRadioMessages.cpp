#include "StdAfx.h"  // PageRadioMessages.cpp -- the "Page radio messages" menu page (id 0x37000000): the two
// message lists of the mission log and the text of the selected message.
// TU name reconstructed; code 0x477490-0x477ca0, .rdata 0x524740-0x5247e7.
// Draw is the ICF-folded copy at 0x47fab0.  This TU keeps the folded
// `MenuPage::Back()` thunk (0x477500) of the captain log, mission order, radio and console
// pages (and PageFore/background).  Image: sh3.exe.
// The two lists are two log books of the mission state (CGameSim::m_units +0x27c8 and +0x27d8; the
// second is also where career messages such as flotilla moves are posted, see CareerUtils.cpp).
// Validating a line shows its title and text.  The two buttons send the radio reports -- despite
// the member names, 0x37000005 sends the patrol report and 0x37000006 the contact report -- and
// are enabled only while CRadioReports has a report pending.
#include "PagesF_ext.h"
#include "../../Mission/MisUnitsConfig.h"   // CMisUnitsConfig::m_log1 / m_log2
#include "../../Stability/Stability.h"
#include "../../Stability/StateDump.h"   // [Debug] CommandLog
class CPageRadioMessages : public MenuPage {
public:
    CPageRadioMessages(MenuItem* parent, const char* name);
    virtual ~CPageRadioMessages() {}
    virtual intptr_t Message(int msg, uintptr_t a, uintptr_t b);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual void Back();
    void FillList(MenuListBox* list, CLogbook* log);
    void ShowMessage(int index, CLogbook* log);

    char m_text[0x10107 - 0x108];   // +0x108
    bool m_showText;                // +0x10107
    MenuControl* m_weatherButton;   // +0x10108  0x37000005
    MenuControl* m_forecastButton;  // +0x1010c  0x37000006
    MenuItem* m_textItem;           // +0x10110  0x37000002
    MenuItem* m_10114;              // +0x10114  0x37000001
    MenuListBox* m_list2;           // +0x10118  0x37000003
    MenuListBox* m_list1;           // +0x1011c  0x37000004
    MenuItem* m_backButton;         // +0x10120  0x3700001c
    MenuItem* m_backHighlight;      // +0x10124  0x3700001d
};

inline CLogbook* Log(CMisLog CMisUnitsConfig::* log);    // defined at the end of the TU

// FUNCTION: SH3 0x00477490
CPageRadioMessages::CPageRadioMessages(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x37000000)
{
    m_showText = false;
    m_text[0] = 0;
    m_forecastButton = 0;
    m_weatherButton = 0;
    m_textItem = 0;
    m_10114 = 0;
    m_list1 = 0;
    m_list2 = 0;
}

// FUNCTION: SH3 0x00477500
void CPageRadioMessages::Back()
{
    MenuPage::Back();
}

// FUNCTION: SH3 0x00477510
void CPageRadioMessages::SaveScrollOrigin()
{
    m_10114 = FindByID(0x37000001, 0, false);
    m_textItem = FindByID(0x37000002, 0, false);
    m_list2 = (MenuListBox*)FindByID(0x37000003, 0, false);
    m_list1 = (MenuListBox*)FindByID(0x37000004, 0, false);
    m_weatherButton = (MenuControl*)FindByID(0x37000005, 0, false);
    m_forecastButton = (MenuControl*)FindByID(0x37000006, 0, false);
    m_backButton = FindByID(0x3700001c, 0, false);
    m_backHighlight = FindByID(0x3700001d, 0, false);
    MenuGroup::SaveScrollOrigin();
    m_textItem->m_text = m_text;
    m_text[0] = 0;
}

// FUNCTION: SH3 0x004775e0
void CPageRadioMessages::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.1f, true);
    m_state = 0;
}

// FUNCTION: SH3 0x00477610
void CPageRadioMessages::FillList(MenuListBox* list, CLogbook* log)
{
    int n = 0;
    for (CLogText* m = (CLogText*)log->m_pFirst; m; m = (CLogText*)m->next) {
        if (m->IsKindOf(0)) {
            if (n >= list->m_numItems)
                list->AddItem(m->m_pszTitle);
            n++;
        }
    }
}

// FUNCTION: SH3 0x00477660
void CPageRadioMessages::ShowMessage(int index, CLogbook* log)
{
    CLogText* m = (CLogText*)log->GetEntry(index);
    if (m && m->IsKindOf(0)) {
        m_text[0] = 0;
        strcat(m_text, m->m_pszTitle);
        strcat(m_text, "\n");
        strcat(m_text, m->m_pszText);
        m_showText = true;
    }
}

// FUNCTION: SH3 0x00477720 CPageRadioMessages::`scalar deleting destructor'

// FUNCTION: SH3 0x00477760
intptr_t CPageRadioMessages::Message(int msg, uintptr_t a, uintptr_t b)
{
    switch (msg) {
    case 0xaaaa000c:                    // LISTBOX_SELECTION_VALIDATED
        if (a == 0x37000003)
            ShowMessage(m_list2->m_sel, Log(&CMisUnitsConfig::m_log2));
        else if (a == 0x37000004)
            ShowMessage(m_list1->m_sel, Log(&CMisUnitsConfig::m_log1));
        break;
    case 0xaaaa0004:                    // BUTTON_RELEASED
        switch (a) {
        case 0x37000005:
            g_pRadioReports->SendPatrolReport(g_pGame->m_sim);
            break;
        case 0x37000006:
            g_pRadioReports->SendContactReport(g_pGame->m_sim);
            break;
        case 0x3700001c:
            m_showText = false;
            break;
        }
        break;
    case 0xaaaa0002:                    // FOCUS_RECEIVED
        STAB_DO(if (!m_backHighlight) break) if (g_MenuFocus_p3 == m_backButton) {   // GB-15
            m_backHighlight->m_state = 1;
            float x, y;
            m_backButton->GetAbsPos(&x, &y);
            m_backHighlight->MoveTo(x - 2.0f, y + 2.0f, m_backButton->m_w + 4.0f, m_backButton->m_h + 4.0f, 0);
        } else
            m_backHighlight->m_state = 0;
        break;
    }
    return MenuGroup::Message(msg, a, b);
}

// FUNCTION: SH3 0x00477970
void CPageRadioMessages::ResetAlpha()
{
    if (CmdLogOn())
        CmdLog("radiopage ResetAlpha this=%p list1=%p list2=%p state=%d", this, m_list1, m_list2, m_state);
    STAB_DO(if (!m_list1 || !m_list2) { MenuPage::ResetAlpha(); Show(true, 0.1f, true); m_state = 1; return; }) m_list1->Clear();   // GB-15
    m_list2->Clear();
    FillList(m_list1, Log(&CMisUnitsConfig::m_log1));
    FillList(m_list2, Log(&CMisUnitsConfig::m_log2));
    m_list1->m_top = __max(0, m_list1->m_numItems - m_list1->m_visible);
    m_list2->m_top = __max(0, m_list2->m_numItems - m_list2->m_visible);
    m_showText = false;
    MenuPage::ResetAlpha();
    Show(true, 0.1f, true);
    m_state = 1;
    SendGameMessage(0x3f000000, 0xaaaa1001, 8, 0xff, 0);
}

// FUNCTION: SH3 0x00477a70
void CPageRadioMessages::Action(float dt)
{
    if (m_state != 1)
        return;
    STAB_RET(!m_weatherButton || !m_forecastButton || !m_list1 || !m_list2) if (g_pRadioReports->HasPendingReport()) {   // GB-15: used here, tested only below
        m_weatherButton->m_focusable = 1;
        m_forecastButton->m_focusable = 1;
    } else {
        m_weatherButton->m_focusable = 0;
        m_forecastButton->m_focusable = 0;
    }
    if (Log(&CMisUnitsConfig::m_log1)->m_nCount != m_list1->m_numItems)
        FillList(m_list1, Log(&CMisUnitsConfig::m_log1));
    if (Log(&CMisUnitsConfig::m_log2)->m_nCount != m_list2->m_numItems)
        FillList(m_list2, Log(&CMisUnitsConfig::m_log2));
    if (m_showText) {
        if (m_list2)
            m_list2->m_state = 0;
        if (m_list1)
            m_list1->m_state = 0;
        if (m_weatherButton)
            m_weatherButton->m_state = 0;
        if (m_forecastButton)
            m_forecastButton->m_state = 0;
        if (m_textItem)
            m_textItem->m_state = 1;
        if (m_backButton)
            m_backButton->m_state = 1;
    } else {
        if (m_list2)
            m_list2->m_state = 1;
        if (m_list1)
            m_list1->m_state = 1;
        if (m_weatherButton)
            m_weatherButton->m_state = 1;
        if (m_forecastButton)
            m_forecastButton->m_state = 1;
        if (m_textItem)
            m_textItem->m_state = 0;
        if (m_backButton)
            m_backButton->m_state = 0;
        if (m_backHighlight)
            m_backHighlight->m_state = 0;
    }
    MenuPage::Action(dt);
}

// ICF-folded into 0x47fab0 (the TDC TU keeps the copy).
void CPageRadioMessages::Draw(void* cam)
{
    if (m_state == 1)
        MenuGroup::Draw(cam);
}

inline CLogbook* Log(CMisLog CMisUnitsConfig::* log)
{
    return &(g_pGame->m_sim->m_units->*log);
}
ENG_X64(MenuItem* CPageRadioMessages_New(MenuItem* parent, const char* name) { return new(__FILE__, __LINE__) CPageRadioMessages(parent, name); })   // D11: the x64 factory (MenuPages.h)
