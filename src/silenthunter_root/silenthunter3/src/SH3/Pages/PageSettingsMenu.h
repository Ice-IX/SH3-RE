// PageSettingsMenu.h -- "Page settings menu" (id 0x05000000), sh3.exe: the settings hub of
// the career menu (Escape and Back return to the career menu 0x04000000): buttons for the
// audio settings (0x6d000000) and the video settings (0x1d000000).
#pragma once
#include "PagesC_ext.h"

class CPageSettingsMenu : public MenuPage {
public:
    CPageSettingsMenu(MenuItem* parent, const char* name);
    virtual ~CPageSettingsMenu() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();

    MenuItem* m_gameplay;       // +0x108  0x5000024
    MenuItem* m_videoButton;    // +0x10c  0x500000a
    MenuItem* m_title;          // +0x110  0x5000009
    char m_titleText[0x100];    // +0x114
    MenuItem* m_pageName;       // +0x214  0x5000008  "OPTIONS"; looked up only
    MenuItem* m_back;           // +0x218  0x500001c
    MenuItem* m_highlight;      // +0x21c  0x500001d
};
