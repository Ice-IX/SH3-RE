// PageCareerHist.h -- the "Page CareerHist" menu page (id 0x09000000, 0x463970-0x464800).
// Image: sh3.exe.  The career summary text; see PageCareerHist.cpp.
#pragma once
#include "menucontrols.h"         // ../Menubase/ via /I

class CPageCareerHist : public MenuPage {
public:
    CPageCareerHist(MenuItem* parent, const char* name);
    virtual ~CPageCareerHist() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void FillText();

    MenuItem* m_pageName;           // +0x108  0x09000008  "CAREER HISTORY" (Name=pagename); looked up only
    MenuItem* m_text;               // +0x10c  0x09000002
    char m_textBuf[0x400];          // +0x110
    MenuItem* m_backButton;         // +0x510  0x09000004
    MenuItem* m_backHighlight;      // +0x514  0x09000005
    MenuItem* m_date;               // +0x518  0x09000003
    char m_dateText[0x34];          // +0x51c
};
