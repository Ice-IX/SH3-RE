#include "StdAfx.h"  // PageHelp.cpp -- the "Page help" menu page (0x4732c0-0x473850): eight help sections
// read from DATA/Menu/<language>_help.txt.  TU and class names reconstructed.
#include "PagesE_ext.h"
#include <ctype.h>
#include "../_pending_game_decls.h"
#include "../../Stability/Stability.h"
class CPageHelp : public MenuPage {
public:
    CPageHelp(MenuItem* parent, const char* name);
    virtual ~CPageHelp();
    virtual intptr_t Message(int msg, uintptr_t id, uintptr_t p);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual void RemapText(char** oldStrings);
    void ShowSection(int i);
    char* ReadSection(FILE* f, int sep, const char* tab);
    void LoadHelp();

    bool m_visible;                 // +0x108
    char* m_sections[8];            // +0x10c
};

// FUNCTION: SH3 0x004732c0
CPageHelp::CPageHelp(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x22000000)
{
    for (int i = 0; i < 8; i++)
        m_sections[i] = NULL;
}

// FUNCTION: SH3 0x00473330
void CPageHelp::Refresh()
{
    m_visible = false;
    MenuPage::Refresh();
    Show(false, 0, true);
    Back();
}

// FUNCTION: SH3 0x00473360
void CPageHelp::Action(float dt)
{
    if (m_state == 1 && m_visible) {
        g_MenuInput.ShowSystemCursor(false);
        MenuPage::Action(dt);
    }
}

extern bool g_b5449a8_y9;               // 0x5449a8 (Game.cpp)

// (Passes the camera pointer, truncated, to NotifyContextChanged every frame, as sh3.exe does.)
// FUNCTION: SH3 0x004733a0
void CPageHelp::Draw(void* cam)
{
    if (m_state == 1) {
        if (!g_b5449a8_y9)
            SH3Commands::NotifyContextChanged((unsigned short)(intptr_t)cam);
        if (m_visible)
            MenuGroup::Draw(cam);
    }
}

// FUNCTION: SH3 0x004733e0
void CPageHelp::ShowSection(int i)
{
    MenuItem* title = FindByID(0x22000070, NULL, true);
    if (title)
        title->SetTextID(i + 0xf6f);
    MenuItem* text = FindByID(0x22000071, NULL, true);
    if (text)
        text->SetText(m_sections[i]);
}

// FUNCTION: SH3 0x00473440
CPageHelp::~CPageHelp()
{
    for (int i = 0; i < 8; i++)
        if (m_sections[i])
            EngFree(m_sections[i]);
}

// FUNCTION: SH3 0x00473490
void CPageHelp::ResetAlpha()
{
    m_visible = false;
    MenuPage::ResetAlpha();
    Show(true, 0, true);
    ShowSection(0);
}

// The help page is opened with the game (CPageGame::ResetAlpha) but stays invisible until the
// help command arrives: message 0xaaaa0022 with id 2 and p = 0 toggle, 1 hide, 2 show (sent by
// the command system).  Buttons 0x22000001..8 pick a section, 0x22000010 closes.
// FUNCTION: SH3 0x004734c0
intptr_t CPageHelp::Message(int msg, uintptr_t id, uintptr_t p)
{
    switch (msg) {
    case 0xaaaa0004:                    // BUTTON_RELEASED
        switch (id) {
        case 0x22000010:
            m_visible = false;
            return 0;
        default: {
            int i = id - 0x22000001;
            if (i >= 0 && i < 8)
                ShowSection(i);
            return 0;
        }
        }
    case 0xaaaa0022:
        if (id == 2) {
            switch (p) {
            case 0:
                m_visible = !m_visible;
                return 0;
            case 1:
                m_visible = false;
                return 0;
            case 2:
                m_visible = true;
                return 0;
            }
        }
        break;
    }
    return 0;
}

// Reads the section after the next line that starts with sep; tabs become tab.
// FUNCTION: SH3 0x00473540
char* CPageHelp::ReadSection(FILE* f, int sep, const char* tab)
{
    char buf[0x1000];
    memset(buf, 0, sizeof(buf));
    int tabLen = tab ? strlen(tab) : 0;
    int c;
    while ((c = getc(f)) != EOF && c != sep)
        ;
    if (c == sep)
        while ((c = getc(f)) != EOF && c != '\n')
            ;
    int n = 0;
    c = getc(f);
    while (c != EOF) {
        if (n >= 0xfff)
            break;
        if (c == sep) {
            ungetc(sep, f);
            break;
        }
        if (c == '\t') {
            if (tabLen && tabLen + n < 0xfff) {
                strcat(buf, tab);
                n += tabLen - 1;
            } else
                buf[n] = ' ';
        } else
            buf[n] = c;
        n++;
        c = getc(f);
    }
    if (c != EOF && n == 0xfff)
        MessageBoxA(NULL, "Help section too big (some text was been truncated)!", "Warning", 0);
    return strcpy((char*)EngAlloc(strlen(buf) + 1, NULL, 0), buf);
}

// FUNCTION: SH3 0x004736e0 CPageHelp::`scalar deleting destructor'

// The help file format: the first non-blank character is the section separator, directly
// followed by an optional tab width (decimal, default 30; tabs become the `T<n>` tab code of
// the menu fonts).  Then 8 sections, each introduced by a line starting with the separator
// (the rest of that line is skipped); a section holds at most 4095 characters.  The section
// titles are menu strings 0xf6f + i.  Reloaded on a language change (RemapText).
// FUNCTION: SH3 0x00473700
void CPageHelp::LoadHelp()
{
    char tab[16]; (void)&MenuStr;   // `(void)&MenuStr': no code
    char path[MAX_PATH];
    sprintf(path, "DATA/Menu/%s_help.txt", GetLanguageStr(GetLanguage(0)));
    FILE* f = fopen(path, "rt");
    if (!f) {
        MessageBoxA(NULL, "Help file not found", "Warning", 0);
        return;
    }
    int sep;
    while ((sep = getc(f)) != EOF && isspace(sep))
        ;
    int size = 0;
    for (int c = getc(f); c != EOF && isdigit(c); c = getc(f))
        size = size * 10 + c - '0';
    if (!size)
        size = 30;
    sprintf(tab, "`T%d`", size);
    for (int i = 0; i < 8; i++) {
        if (m_sections[i])
            EngFree(m_sections[i]);
        m_sections[i] = ReadSection(f, sep, tab);
    }
    fclose(f); STAB_DO(ShowSection(0))   // GB-18: the text item points at the new section, not the freed one
}

// FUNCTION: SH3 0x00473830
void CPageHelp::RemapText(char** oldStrings)
{
    LoadHelp();
}

// FUNCTION: SH3 0x00473840
void CPageHelp::SaveScrollOrigin()
{
    MenuGroup::SaveScrollOrigin();
    LoadHelp();
}
ENG_X64(MenuItem* CPageHelp_New(MenuItem* parent, const char* name) { return new(__FILE__, __LINE__) CPageHelp(parent, name); })   // D11: the x64 factory (MenuPages.h)
