// PageAwards.h -- the "Page Awards" menu page (id 0x12000000, 0x464800-0x464dd0).
// Image: sh3.exe.  The player's medals; see PageAwards.cpp.
#pragma once
#include "menucontrols.h"         // ../Menubase/ via /I

class CPageAwards : public MenuPage {
public:
    CPageAwards(MenuItem* parent, const char* name);
    virtual ~CPageAwards() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void ShowAwards();

    MenuItem* m_pageName;           // +0x108  0x12000009  "AWARDS" (Name=pagename); looked up only
    MenuItem* m_date;               // +0x10c  0x1200000c
    MenuItem* m_medals[6];          // +0x110  0x12000003..0x12000008
    MenuItem* m_backButton;         // +0x128  0x1200000a
    MenuItem* m_backHighlight;      // +0x12c  0x1200000b
    char m_dateText[0x34];          // +0x130
};
