// PageLogs.h -- the "Page Logs" menu page (id 0x06000000, 0x456910-0x457030).
// Image: sh3.exe.  The career logs hub (six entry buttons); see PageLogs.cpp.
#pragma once
#include "menucontrols.h"         // ../Menubase/ via /I

class CPageLogs : public MenuPage {
public:
    CPageLogs(MenuItem* parent, const char* name);
    virtual ~CPageLogs() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();

    MenuControl* m_buttons[6];      // +0x108  0x06000001..0x06000006
    MenuItem* m_pageName;           // +0x120  0x06000008  "LOGS"; looked up only
    MenuItem* m_backButton;         // +0x124  0x06000007
    MenuItem* m_backHighlight;      // +0x128  0x0600000a
};
