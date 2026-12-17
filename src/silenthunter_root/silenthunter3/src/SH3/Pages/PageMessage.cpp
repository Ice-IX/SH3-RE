#include "StdAfx.h"  // PageMessage.cpp -- the "Page message" modal message box (id 0x10000000).
// TU name reconstructed; code 0x43d330-0x43dea4, .rdata 0x520644-0x5207cb.
#include "PagesC_ext.h"
#include "PageMessage.h"
#include "../../Stability/Stability.h"

// FUNCTION: SH3 0x0043d330
void CPageMessage::SaveScrollOrigin()
{
    MoveTo(320.0f, 300.0f, 0, 0, 0);
    m_title = (MenuStaticText*)FindByID(0x10000001, 0, 0);
    m_text = (MenuStaticText*)FindByID(0x64, 0, 0);
    for (int i = 0; i < 4; i++) {
        m_buttons[i] = (MenuButton*)FindByID(i + 7, 0, 0);
        m_buttons[i]->m_state = 0;
        if (i == 0)
            m_buttons[i]->SetNavigation(0, 0, 10, 8);
        else if (i == 3)
            m_buttons[i]->SetNavigation(0, 0, 9, 7);
        else
            m_buttons[i]->SetNavigation(0, 0, i + 6, i + 8);
        m_buttons[i]->m_hotKey = 13;
    }
    m_back = (MenuStaticBmp*)FindByID(0x10000002, 0, 0);
    m_numButtons = 4;
    m_done = true;
    m_result = 0;
    m_running = false;
    m_unused_118 = -10.0f;
    m_unused_11c = 0x100;
    m_unused_120 = 0x80;
    m_state = 0;
    Show(false, 0, true);
    m_unused_12c = 0;
    m_escape = false;
    m_stabLabels = 0;   // SH3B-41
    m_defaultFocus = 7;
    MenuGroup::SaveScrollOrigin();
}

// Lays out 1..4 buttons (64 x 32 each, centred in the 256-pixel box), shows the box and blocks
// in Action until it is closed.  *result: in = button to focus first, out = button pressed
// (unchanged when Escape closed the box).
// FUNCTION: SH3 0x0043d460
void CPageMessage::Run(int numButtons, char* title, char* text, int* result, char** labels)
{
    // SH3B-41: a box asked for while this one runs (code reached through the modal loop's DoFrame) replaced the
    // outer box, whose loop then ended at once with its default answer and no question seen.  Now the nested box
    // runs on its own, then the outer box is shown again (texts, buttons, focus, modal state) and its loop goes on.
    // No nesting: unchanged.
    if (StabOn() && m_running && m_stabLabels) {
        char* oTitle = m_title->m_text;
        char* oText = m_text->m_text;
        int oNum = m_numButtons;
        int* oResult = m_result;
        char** oLabels = m_stabLabels;
        MenuItem* oPrevFocus = m_prevFocus;
        MenuItem* oPrevModal = g_MenuInput.m_prevModal;
        m_running = false;                      // (the original Run clears it too: the nested loop runs)
        Run(numButtons, title, text, result, labels);
        Layout(oNum, oTitle, oText, oLabels);
        m_result = oResult;
        ResetAlpha();                           // shown, m_done false, focus on *m_result, modal again
        m_prevFocus = oPrevFocus;
        g_MenuInput.m_prevModal = oPrevModal;   // what the outer Refresh restores
        m_running = true;                       // the outer Action loop is still on the stack
        return;
    }
    Layout(numButtons, title, text, labels);
    m_result = result;
    m_running = false;
    ResetAlpha();
    bool cursor = g_MenuInput.IsSystemCursorVisible();
    g_MenuInput.ShowSystemCursor(false);
    Action(g_Timer.GetSeconds(0));
    g_MenuInput.ShowSystemCursor(cursor);
    Refresh();
}

// The texts and the 1..4 buttons of the box (Run's first part).
void CPageMessage::Layout(int numButtons, char* title, char* text, char** labels)
{
    m_stabLabels = labels;   // SH3B-41
    m_title->m_text = title;
    m_text->m_text = text;
    m_numButtons = numButtons;
    for (int i = 0; i < numButtons; i++)
        m_buttons[i]->SetText(labels[i]);
    switch (numButtons) {
    case 1:
        m_buttons[0]->MoveTo(96.0f, 33.0f, 64.0f, 32.0f, 0);
        m_buttons[0]->m_state = 1;
        m_buttons[1]->m_state = 0;
        m_buttons[2]->m_state = 0;
        m_buttons[3]->m_state = 0;
        break;
    case 2:
        m_buttons[0]->MoveTo(63.0f, 33.0f, 64.0f, 32.0f, 0);
        m_buttons[1]->MoveTo(129.0f, 33.0f, 64.0f, 32.0f, 0);
        m_buttons[0]->m_state = 1;
        m_buttons[1]->m_state = 1;
        m_buttons[2]->m_state = 0;
        m_buttons[3]->m_state = 0;
        break;
    case 3:
        m_buttons[0]->MoveTo(31.0f, 33.0f, 64.0f, 32.0f, 0);
        m_buttons[1]->MoveTo(96.0f, 33.0f, 64.0f, 32.0f, 0);
        m_buttons[2]->MoveTo(161.0f, 33.0f, 64.0f, 32.0f, 0);
        m_buttons[0]->m_state = 1;
        m_buttons[1]->m_state = 1;
        m_buttons[2]->m_state = 1;
        m_buttons[3]->m_state = 0;
        break;
    default:
        m_buttons[0]->MoveTo(-1.0f, 33.0f, 64.0f, 32.0f, 0);
        m_buttons[1]->MoveTo(64.0f, 33.0f, 64.0f, 32.0f, 0);
        m_buttons[2]->MoveTo(128.0f, 33.0f, 64.0f, 32.0f, 0);
        m_buttons[3]->MoveTo(193.0f, 33.0f, 64.0f, 32.0f, 0);
        m_buttons[0]->m_state = 1;
        m_buttons[1]->m_state = 1;
        m_buttons[2]->m_state = 1;
        m_buttons[3]->m_state = 1;
        break;
    }
}

// FUNCTION: SH3 0x0043d720
void CPageMessage::ResetAlpha()
{
    m_state = 1;
    Show(true, 0.5f, true);
    m_prevFocus = g_MenuFocus_p3;
    m_done = false;
    MenuGroup::ResetAlpha();
    if (m_result && *m_result >= 0 && *m_result < 4)
        MenuItem::SetFocus(m_buttons[*m_result], true);
    g_MenuInput.SetModal(this);
    g_MenuInput.SetCursor(0);
}

// FUNCTION: SH3 0x0043d7a0
void CPageMessage::Refresh()
{
    m_state = 0;
    g_MenuFocus_p3 = m_prevFocus;
    g_MenuInput.RestoreModal();
}

// The modal loop: once shown, Action does not return until a button or Escape ends the box.
// It runs whole frames itself (DoFrame: the message pump, the game update and rendering), so
// the game keeps running behind the box; CGame::Action freezes the other menus meanwhile
// (m_running).  Run() calls it directly, which is why Ask() can return the answer.
// FUNCTION: SH3 0x0043d7c0
void CPageMessage::Action(float dt)
{
    if (m_running || !m_state)
        return;
    m_running = true;
    MenuItem::Action(dt);
    while (!m_done) {
        MenuGroup::Action(g_frameTime_q5);
        DoFrame();
        if (sInput::Input->keys[VK_ESCAPE] == 0.0f) {
            m_escape = false;
        } else if (!m_escape && g_MenuInput.m_pressed[VK_ESCAPE]) {
            m_escape = true;
            m_done = true;
            g_MenuInput.m_prev[VK_ESCAPE] = 0;
        }
        if (g_pGame->Idle() == 2)
            RequestQuit();
    }
    m_running = false;
}

// menucontrols.h inlines emitted here first:
// FUNCTION: SH3 0x0043d8a0 MenuGroup::~MenuGroup
// FUNCTION: SH3 0x0043d8c0 MenuGroup::CloneItem
// FUNCTION: SH3 0x0043d900 MenuGroup::GetClassID
// FUNCTION: SH3 0x0043d910 MenuGroup::IsKindOf

// FUNCTION: SH3 0x0043d940
CPageMessage::CPageMessage(MenuItem* parent, const char* name)
    : MenuGroup(parent, name, 0x10000000)
{
    if (g_bMenusFromIni)
        return;
    MoveTo(320.0f, 300.0f, 0, 0, 0);
    m_title = new MenuStaticText(this, NULL, 0x10000001);
    m_title->MenuText::SetTextEx("", g_pMenuFonts->GetFont(0), 0x15);
    m_title->MoveTo(2.0f, 126.0f, 252.0f, 24.0f, 0);
    ColorToQuat(0x676767ff, *(Quat*)m_title->m_tint, true);
    m_text = new MenuStaticText(this, NULL, 0x64);
    m_text->SetTextIDEx(0, g_pMenuFonts->GetFont(1), 0x15);
    m_text->MoveTo(1.0f, 141.0f, 254.0f, 102.0f, 0);
    ColorToQuat(0x676767ff, *(Quat*)m_text->m_tint, true);
    for (int i = 0; i < 4; i++) {
        m_buttons[i] = new MenuButton(this, "Button", i + 7, 1, 13, 3);
        SetButtonBitmap(m_buttons[i], 3, "DATA/Menu/Data/CBS03a.tga", 1, 9, 0, 0, 1.0f, 1.0f);
        m_buttons[i]->m_font = g_pMenuFonts->GetFont(1);
        m_buttons[i]->SetText("");
        m_buttons[i]->m_format = 5;
        m_buttons[i]->m_sounds[3] = 0x676767ff;
        m_buttons[i]->m_sounds[1] = 0x676767ff;
        m_buttons[i]->m_sounds[2] = 0x676767ff;
        m_buttons[i]->m_sounds[0] = 0x676767ff;
        m_buttons[i]->m_state = 0;
        m_buttons[i]->m_hotKey = 13;
        if (i == 0)
            m_buttons[i]->SetNavigation(0, 0, 10, 8);
        else if (i == 3)
            m_buttons[i]->SetNavigation(0, 0, 9, 7);
        else
            m_buttons[i]->SetNavigation(0, 0, i + 6, i + 8);
        m_buttons[i]->MoveTo(i * 65.0f + 1.0f, 33.0f, 64.0f, 32.0f, 0);
    }
    m_back = new MenuStaticBmp(this, NULL, 0x10000002);
    m_back->SetBitmap(0, "DATA/Menu/Data/CBS03.tga", 0, 2, (unsigned int)-2, 0, 0, 1.0f, 1.0f);
    m_back->MoveTo(0, 128.0f, 256.0f, 128.0f, 0);
    m_back->m_frame = 4;
    m_numButtons = 4;
    m_done = true;
    m_result = 0;
    m_running = false;
    m_unused_118 = -10.0f;
    m_unused_11c = 0x100;
    m_unused_120 = 0x80;
    m_state = 0;
    Show(false, 0, true);
    m_defaultFocus = 7;
    m_unused_12c = 0;
    m_escape = false;
    m_stabLabels = 0;   // SH3B-41
}

// Scalar deleting destructor (the destructor is MenuGroup's empty inline one):
// FUNCTION: SH3 0x0043dce0 CPageMessage::`scalar deleting destructor'

// FUNCTION: SH3 0x0043dd20
void CPageMessage::ShowOK(char* title, char* text)
{
    char* labels[4];
    int result;
    labels[1] = "";
    labels[2] = "";
    labels[3] = "";
    labels[0] = MenuStr(12);
    Run(1, title, text, &result, labels);
}

// FUNCTION: SH3 0x0043dd70
int CPageMessage::Ask(char* title, char* text, int def)
{
    int result = def;
    char* labels[4];
    labels[2] = "";
    labels[3] = "";
    labels[0] = MenuStr(10);
    labels[1] = MenuStr(11);
    Run(2, title, text, &result, labels);
    return result;
}

// Button ids are 7..10: the focused button gets font 0, the others font 1; a click
// (BUTTON_RELEASED) stores its index 0..3 in *m_result and ends the loop.
// FUNCTION: SH3 0x0043dde0
int CPageMessage::Message(int msg, unsigned int id, unsigned int p)
{
    if (!m_state)
        return 0;
    int i = id - 7;
    switch (msg) {
    case 0xaaaa0001:
        if (i >= 0 && i < 4)
            m_buttons[i]->m_font = g_pMenuFonts->GetFont(1);
        break;
    case 0xaaaa0002:
        if (i >= 0 && i < 4)
            m_buttons[i]->m_font = g_pMenuFonts->GetFont(0);
        break;
    case 0xaaaa0004:
        m_done = true;
        if (m_result) {
            *m_result = i;
            if (*m_result >= 4)
                *m_result -= 4;
        }
        break;
    }
    return MenuGroup::Message(msg, id, p);
}
