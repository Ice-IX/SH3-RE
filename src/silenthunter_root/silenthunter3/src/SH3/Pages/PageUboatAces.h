// PageUboatAces.h -- the "Page UboatAces" menu page (id 0x13000000, 0x464dd0-0x465840).
// Image: sh3.exe.  The aces' tonnage ranking (names column m_text, tonnage column m_text2).
#pragma once
#include "menucontrols.h"         // ../Menubase/ via /I

class CPageUboatAces : public MenuPage {
public:
    CPageUboatAces(MenuItem* parent, const char* name);
    virtual ~CPageUboatAces() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void FillList();
    void TakeBest(float* values, float* best, int* index);          // 0x465060

    MenuItem* m_pageName;           // +0x108  0x13000008  "UBOAT ACES" (Name=PageName); looked up only
    MenuItem* m_text;               // +0x10c  0x13000002
    char m_textBuf[0x800];          // +0x110
    char m_text2Buf[0x800];         // +0x910
    MenuItem* m_backButton;         // +0x1110 0x13000004
    MenuItem* m_backHighlight;      // +0x1114 0x13000005
    MenuItem* m_date;               // +0x1118 0x13000003
    MenuItem* m_text2;              // +0x111c 0x13000006
    char m_dateText[0x34];          // +0x1120
};
