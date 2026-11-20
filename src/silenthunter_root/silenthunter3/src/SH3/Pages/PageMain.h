// PageMain.h -- "Page main" (id 0x63000000): the main menu (sh3.exe).  It also shows the
// player's rank and name and the version of sh3.exe (from its version resource).
#pragma once
#include "PagesC_ext.h"

class CPageMain : public MenuPage {
public:
    CPageMain(MenuItem* parent, const char* name);
    virtual ~CPageMain() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);   // 0x44b680, pending
    virtual void ResetAlpha();                                       // 0x44bdc0, pending
    virtual void Refresh();
    virtual void SaveScrollOrigin();

    MenuItem* m_buttons[10];    // +0x108  0x63000001..0x6300000a
    MenuItem* m_name;           // +0x130  0x63000012
    MenuItem* m_loading;        // +0x134  0x63000014
    char m_nameText[0x100];     // +0x138
    MenuItem* m_rank;           // +0x238  0x63000013
    MenuItem* m_back;           // +0x23c  0x6300001c
    MenuItem* m_highlight;      // +0x240  0x6300001d
    char m_version[0x40];       // +0x244  shown in 0x63000070
};
