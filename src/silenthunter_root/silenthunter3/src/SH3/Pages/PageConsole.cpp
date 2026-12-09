#include "StdAfx.h"  // PageConsole.cpp -- the "Page Console" menu page (id 0x21000000): the in-game command
// console ("GameConsole" runtime object) with its output window and edit line.
// TU name reconstructed; code 0x478d20-0x4793b0, .rdata 0x5249f0-0x524aab.
// Back is the ICF-folded copy at 0x477500 (PageRadioMessages.cpp).
#include "PagesF_ext.h"
#include "../../Stability/Stability.h"

// The "GameConsole" runtime object (Message(0x3918b496) gives this interface).
struct IConsoleBuffer {
    virtual void _v0(); virtual void _v1(); virtual void _v2();
    virtual bool IsScrolled();                      // slot 3  the first line is partial
    virtual char* GetText();                        // slot 4
};
struct IGameConsole {
    virtual void _v0();
    virtual IConsoleBuffer* GetBuffer();            // slot 1
    virtual void _v2(); virtual void _v3();
    virtual void Execute(char* line);               // slot 4
    virtual char* GetLastLine();                    // slot 5
};

class CPageConsole : public MenuPage {
public:
    CPageConsole(MenuItem* parent, const char* name);
    virtual ~CPageConsole() {}
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual void Back();
    void DrawOutput(void* cam);
    int CountLines();

    MenuEditBox* m_edit;            // +0x108  0x21000003
    MenuItem* m_output;             // +0x10c  0x21000002
    int m_scroll;                   // +0x110  lines scrolled back
    IGameConsole* m_console;        // +0x114
    bool m_systemCursor;            // +0x118
    bool m_stabPushed;              // +0x119  SH3A-37 (c), not in sh3.exe: ResetAlpha entered "Console" and Refresh has not popped it
};

// FUNCTION: SH3 0x00478d20
CPageConsole::CPageConsole(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x21000000)
{
    m_console = 0;
    m_scroll = 0;
    m_systemCursor = false;
    m_stabPushed = false;   // SH3A-37 (c)
}

// FUNCTION: SH3 0x00478d70
void CPageConsole::SaveScrollOrigin()
{
    m_output = FindByID(0x21000002, 0, false);
    m_output->MenuText::SetText("");
    m_edit = (MenuEditBox*)FindByID(0x21000003, 0, false);
    m_edit->SetText("");
    m_defaultFocus = 0x21000003;
}

// Opening the console creates the "GameConsole" runtime object (a plugin; without it the page
// does not open), enters the "Console" command context and stops the time unless the
// mission's objectives object is in mode 1.  Closing undoes it.  Opening the final page
// (0x20000000) or the net final page (0x54000000) closes the console.
// FUNCTION: SH3 0x00478dd0
void CPageConsole::ResetAlpha()
{
    sRuntimeInstance* obj = sRuntimeClass::Create("GameConsole", &g_pGame->subObjects,
                                                  (unsigned int)g_pGame->m_sim, 0);
    m_console = obj ? (IGameConsole*)obj->Message(0x3918b496, 0, 0) : 0;
    if (!m_console)
        return;
    m_defaultFocus = 0x21000003;
    MenuPage::ResetAlpha();
    Show(true, 0.1f, true);
    m_state = 1;
    m_scroll = 0;
    MenuItem::SetFocus(m_edit, true);
    m_edit->m_editing = true;
    m_systemCursor = g_MenuInput.IsSystemCursorVisible();
    g_MenuInput.ShowMenuCursor(0);
    if (!SH3Commands::IsContextActive("Console")) {
        EnterContext("Console");
        m_stabPushed = true;   // SH3A-37 (c)
    }
    if (*(int*)((char*)g_pGame->m_sim->m_mission + 4) != 1)    // objectives mode
        StopTime(true, false);
}

// FUNCTION: SH3 0x00478ed0
void CPageConsole::Refresh()
{
    // SH3A-37 (c): the pop only when ResetAlpha pushed "Console" (a second Refresh, e.g. Action's when the final page
    // opens and then the page's own close, or a Refresh without a successful ResetAlpha, popped another page's
    // command context).  One open / one close: unchanged.
    if (!StabOn() || m_stabPushed)
        SH3Commands::PopContext();
    m_stabPushed = false;
    StopTime(false, false);
    MenuPage::Refresh();
    Show(false, 0.1f, true);
    m_state = 0;
    g_MenuInput.RestoreModal();
    if (m_systemCursor)
        g_MenuInput.ShowSystemCursor(true);
}

// FUNCTION: SH3 0x00478f30
void CPageConsole::Action(float dt)
{
    if (m_state != 1)
        return;
    g_MenuInput.ShowSystemCursor(false);
    if (SH3Commands::IsContextActive("Pause"))
        SH3Commands::PopContext();
    if (IsPageActive(0x20000000) || IsPageActive(0x54000000))
        Refresh();
    g_MenuInput.SetModal(m_edit);
    m_edit->m_editing = true;
    MenuPage::Action(dt);
}

// FUNCTION: SH3 0x00478fc0
void CPageConsole::DrawOutput(void* cam)
{
    if (!m_console || !m_console->GetBuffer())
        return;
    float x, y;
    m_output->GetAbsPos(&x, &y);
    char* text = m_console->GetBuffer()->GetText();
    if (!text)
        return;
    if (m_console->GetBuffer()->IsScrolled()) {
        while (*text && *text != '\n')
            text++;
    }
    int visible = ((CFontBase*)m_output->m_font)->GetLinesFit(m_output->m_h, 1.0f);
    int first = ((CFontBase*)m_output->m_font)->ComputeLines(x, y, m_output->m_w, m_output->m_h, text,
                                                       m_output->m_format, 1.0f, 1.0f)
                - m_scroll - visible;
    if (first < 0)
        first = 0;
    ((CFontBase*)m_output->m_font)->DrawText(cam, x, y, m_output->m_w, m_output->m_h, text,
                                          m_output->m_format, QuatToColor(*(Quat*)m_output->m_tint),
                                          1.0f, 1.0f, 0, 0, 0, first);
}

// Enter executes the edit line; key messages (0xaaaa0019, a = virtual key, b = 0 on press):
// Page Up / Page Down scroll the output by 3 lines, Up recalls the last command, Down clears.
// FUNCTION: SH3 0x00479210
int CPageConsole::Message(int msg, unsigned int a, unsigned int b)
{
    switch (msg) {
    case 0xaaaa0009:                    // EDITBOX_ENDEDIT
        m_console->Execute(m_edit->m_text);
        m_edit->SetText("");
        m_edit->m_editing = true;
        m_scroll = 0;
        break;
    case 0xaaaa0019:                    // key
        if (a == 0x21) {                // page up
            if (!b) {
                int lines = CountLines();
                if (lines > 0) {
                    m_scroll += 3;
                    if (m_scroll > lines)
                        m_scroll = lines - 1;
                }
            }
        } else if (a == 0x22) {         // page down
            if (!b) {
                m_scroll -= 3;
                if (m_scroll < 0)
                    m_scroll = 0;
            }
        } else if (a == 0x26) {         // up: recall the last line
            if (!b) {
                m_edit->SetText(m_console->GetLastLine());
                m_edit->m_editing = true;
                m_edit->m_cursor = strlen(m_console->GetLastLine());
            }
        } else if (a == 0x28) {         // down: clear the line
            if (!b) {
                m_edit->SetText("");
                m_edit->m_editing = true;
            }
        }
        break;
    }
    return MenuGroup::Message(msg, a, b);
}

// ICF-folded into 0x477500 (annotated in PageRadioMessages.cpp).
void CPageConsole::Back()
{
    MenuPage::Back();
}

// FUNCTION: SH3 0x00479110
int CPageConsole::CountLines()
{
    if (!m_console || !m_console->GetBuffer())
        return -1;
    float x, y;
    m_output->GetAbsPos(&x, &y);
    char* text = m_console->GetBuffer()->GetText();
    if (!text)
        return -1;
    return ((CFontBase*)m_output->m_font)->ComputeLines(x, y, m_output->m_w, m_output->m_h, text,
                                                  m_output->m_format, 1.0f, 1.0f);
}

// FUNCTION: SH3 0x004791a0
void CPageConsole::Draw(void* cam)
{
    if (m_state == 1) {
        MenuGroup::Draw(cam);
        DrawOutput(cam);
    }
}

// FUNCTION: SH3 0x004791d0 CPageConsole::`scalar deleting destructor'
