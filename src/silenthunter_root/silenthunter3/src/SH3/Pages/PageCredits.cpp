#include "StdAfx.h"  // PageCredits.cpp -- the "Page credits" menu page (0x472370-0x472940): the credits text,
// read from DATA/Menu/credits[_ge|_fr].crd (scrambled) or .zzz, scrolled by an
// "Anim Scroll" control.  TU and class names reconstructed.
#include "PagesE_ext.h"
#include "../../FileManager/FileManager.h"
#include "../../Stability/Stability.h"
// The credits lines (0x5475b8, 400 lines of 0x80): the TU's whole .bss (51,200 bytes, zero in
// the image).
char g_CreditLines[400][0x80];

class CPageCredits : public MenuPage {
public:
    CPageCredits(MenuItem* parent, const char* name);
    virtual ~CPageCredits() {} virtual void Action(float dt);   // == CPageNetLogin::Action (0x486a30) (ICF)
    virtual intptr_t Message(int msg, uintptr_t id, uintptr_t p);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void LoadCredits();

    MenuItem* m_backButton;         // +0x108  0x1e00000a
    MenuItem* m_backHighlight;      // +0x10c  0x1e00000b
    CMenuAnimScroll* m_scroll;     // +0x110  0x1e000002
    MenuItem* m_pageName;           // +0x114  0x1e000013  "CREDITS"; looked up only
};

// FUNCTION: SH3 0x00472370
CPageCredits::CPageCredits(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x1e000000)
{
    m_closeOnFadeOut = true;
    m_escPage = 0x63000000;
}

// FUNCTION: SH3 0x004723c0
void CPageCredits::SaveScrollOrigin()
{
    m_backButton = FindByID(0x1e00000a, NULL, false);
    m_backHighlight = FindByID(0x1e00000b, NULL, false);
    m_backHighlight->m_state = 0;
    m_scroll = (CMenuAnimScroll*)FindByID(0x1e000002, NULL, false);
    m_scroll->m_format = 1;
    m_scroll->m_lineHeight = 0x16;
    m_scroll->m_speed = 35.0f;
    ColorToQuat(0xebcf99ff, *(Quat*)m_scroll->m_tint, true);
    m_pageName = FindByID(0x1e000013, NULL, false);
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00472470
intptr_t CPageCredits::Message(int msg, uintptr_t id, uintptr_t p)
{
    TraceMenuMessage("Credits", msg, id, p);
    switch (msg) {
    case 0xaaaa0004:                    // BUTTON_RELEASED
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407) && id - 0x1e00000a == 0)
            Open(m_escPage, 0);
        break;
    case 0xaaaa0002:                    // FOCUS_RECEIVED
        if (g_MenuFocus_p3 && g_MenuFocus_p3->IsKindOf(0x407)) {
            if (id - 0x1e000001 == 0)
                m_backHighlight->m_state = 0;
            else if (id - 0x1e00000a == 0) {
                m_backHighlight->m_state = 1;
                float x, y;
                m_backButton->GetAbsPos(&x, &y);
                m_backHighlight->MoveTo(x - 2.0f, y + 2.0f, m_backButton->m_w + 4.0f, m_backButton->m_h + 4.0f, 0);
            }
        }
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

// The credits file by text language (0 English: credits, 1 German: credits_ge, 2 French:
// credits_fr): <name>.crd if its first byte is 0xae (the rest is decoded with the config
// cipher CCfgCrypt, seeded by the second byte), else the plain text <name>.zzz.  Up to 400
// lines of up to 127 characters, scrolled at 35 pixels per second, 22 lines visible.
// FUNCTION: SH3 0x004725d0
void CPageCredits::LoadCredits()
{
    CStdFile file;
    bool decoded = false;
    char name[MAX_PATH];
    STAB_DO(strcpy(name, "DATA/Menu/credits")) switch (GetLanguage(0)) {   // SH3A-26: a text language outside 0..2 left name uninitialised
    case 0:
        strcpy(name, "DATA/Menu/credits");
        break;
    case 1:
        strcpy(name, "DATA/Menu/credits_ge");
        break;
    case 2:
        strcpy(name, "DATA/Menu/credits_fr");
        break;
    }
    CCfgCrypt crypt;
    char path[MAX_PATH];
    char line[0x200];
    char data[0x7d00];
    sprintf(path, "%s.crd", name);
    if (file.Open(path, 1, data, 0x7d00)) {
        if ((unsigned char)data[0] == 0xae) {
            crypt.ResetData();
            crypt.SetLastChar(data[1]);
            crypt.DecodeVector(data + 2, file.GetSize() - 2);
            data[0] = ' ';
            data[1] = '\n';
            decoded = true;
        } else
            file.Close();
    }
    sprintf(path, "%s.zzz", name);
    if (decoded || file.Open(path, 1, data, 0x7d00)) {
        int i = 0;
        do {
            if (file.ReadTextLine(line) >= 0) {
                StrCopyN(g_CreditLines[i], line, 0x80);
                m_scroll->AddLine(g_CreditLines[i]);
            }
        } while (++i < 400 && !file.Eof());
        file.Close();
    }
}

// FUNCTION: SH3 0x00472860
void CPageCredits::ResetAlpha()
{
    MenuPage::ResetAlpha();
    Show(true, 0.5f, true);
    m_scroll->m_time = 0;
    ((CPageFore*)FindGameObject(0x62000000))->m_title->m_state = 0;
    m_backHighlight->m_state = 0;
    m_scroll->Restart();
    LoadCredits();
}

// FUNCTION: SH3 0x004728e0
void CPageCredits::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.5f, true);
}

// FUNCTION: SH3 0x00472900 CPageCredits::`scalar deleting destructor'

// Folded (ICF) with CPageNetLogin::Action (0x486a30): the vftable slot points there.
void CPageCredits::Action(float dt)
{
    MenuPage::Action(dt);
}
ENG_X64(MenuItem* CPageCredits_New(MenuItem* parent, const char* name) { return new(__FILE__, __LINE__) CPageCredits(parent, name); })   // D11: the x64 factory (MenuPages.h)
