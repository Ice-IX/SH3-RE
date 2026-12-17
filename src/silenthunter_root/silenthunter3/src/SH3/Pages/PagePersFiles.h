// PagePersFiles.h -- the "Page PersFiles" menu page (id 0x14000000, 0x465840-0x465b30).
// Image: sh3.exe.
#pragma once
#include "menucontrols.h"         // ../Menubase/ via /I

class CPagePersFiles : public MenuPage {
public:
    CPagePersFiles(MenuItem* parent, const char* name);
    virtual ~CPagePersFiles() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();

    MenuItem* m_pageName;           // +0x108  0x14000008  "PERSONAL FILES" (Name=PageName); looked up only
    MenuItem* m_text;               // +0x10c  0x14000002
    MenuItem* m_backButton;         // +0x110  0x14000003
    MenuItem* m_backHighlight;      // +0x114  0x14000004
    char m_textBuf[0x400];          // +0x118
    MenuItem* m_pageItems[2];       // +0x518  0x14000000..  [0] the page itself, [1] 0x14000001 "Back" bitmap array; looked up only
};
