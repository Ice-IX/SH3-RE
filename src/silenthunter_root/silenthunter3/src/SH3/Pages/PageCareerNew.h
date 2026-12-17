// PageCareerNew.h -- "Page career new" (id 0x03000000).
// Image: sh3.exe.  New / load / continue career for the chosen player name.
#pragma once
#include "PagesC_ext.h"

class CPageCareerNew : public MenuPage {
public:
    CPageCareerNew(MenuItem* parent, const char* name);
    virtual ~CPageCareerNew() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);   // 0x450920, pending
    virtual void ResetAlpha();                                       // 0x450de0, pending
    virtual void Refresh();     // == CPageSettingsMenu::Refresh (ICF, 0x451f30)
    virtual void SaveScrollOrigin();

    MenuButton* m_buttons[2];   // +0x108  0x3000001, 0x3000002
    MenuButton* m_continueButton; // +0x110  0x3000005  "CONTINUE CAREER" (Name=ContinueCareer)
    MenuItem* m_title;          // +0x114  0x3000003
    int m_unused_118;           // +0x118  nothing reads or writes it (all modules; the class functions)
    char m_titleText[0x100];    // +0x11c
    MenuItem* m_pageName;       // +0x21c  0x3000004  "NEW CAREER"; looked up only
    MenuItem* m_back;           // +0x220  0x300001c
    MenuItem* m_highlight;      // +0x224  0x300001d
};
