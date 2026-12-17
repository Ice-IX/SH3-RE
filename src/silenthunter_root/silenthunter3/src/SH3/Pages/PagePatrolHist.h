// PagePatrolHist.h -- the "Page PatrolHist" menu page (id 0x08000000, 0x462340-0x463970).
// Image: sh3.exe.  The patrol reports of the career; see PagePatrolHist.cpp.
#pragma once
#include "menucontrols.h"         // ../Menubase/ via /I

class CPagePatrolHist : public MenuPage {
public:
    CPagePatrolHist(MenuItem* parent, const char* name);
    virtual ~CPagePatrolHist() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void ShowPatrol(int index);
    void FillPatrolList();

    MenuItem* m_pageName;           // +0x108  0x08000008  "PATROL HISTORY" (Name=pagename); looked up only
    MenuItem* m_text;               // +0x10c  0x08000002
    char m_textBuf[0x1400];         // +0x110
    MenuItem* m_backButton;         // +0x1510 0x08000004
    MenuItem* m_backHighlight;      // +0x1514 0x08000005
    MenuListBox* m_patrols;         // +0x1518 0x08000003
    MenuControl* m_captainLogButton; // +0x151c 0x08000007  "View Captain's Log"
    MenuItem* m_date;               // +0x1520 0x08000006
    char m_dateText[0x34];          // +0x1524
};
