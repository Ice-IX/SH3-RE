// PageCareer.h -- "Page career" (id 0x69000000): start-of-career choices (four rows of three
// tabs) with the player's name, rank and renown.  Image: sh3.exe.
#pragma once
#include "PagesC_ext.h"

class CPageCareer : public MenuPage {
public:
    CPageCareer(MenuItem* parent, const char* name);
    virtual ~CPageCareer() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void UpdateButtons();
    void UpdateTabs();

    MenuItem* m_name;               // +0x108  0x6900000f
    MenuItem* m_renown;             // +0x10c  0x69000010
    MenuItem* m_pageName;           // +0x110  0x6900000e  created with string 0xcd at the page-name position
    MenuItem* m_pUnderConstruction; // +0x114  0x6900001f text 0x1c2 ("Under Construction"): shown for every tab but row 0 / column 1
    int m_row;                      // +0x118  checked tab of the first row
    int m_column;                   // +0x11c  checked tab of the active row
    int m_unused_120;               // +0x120  nothing reads or writes it (all modules; the class functions: their +0x120 stores are MenuRadio::m_group)
    char m_nameText[0x100];         // +0x124
    char m_renownText[0x34];        // +0x224
    MenuStaticBmp* m_back;          // +0x258  0x69000035
    MenuRadio* m_tabs[4][3];        // +0x25c  0x69000001..0x6900000c
    MenuStatBmpArray* m_pBoatPicture; // +0x28c  0x27b50001 the boat picture (Typ7.tga), shown for row 0 / column 1 (UpdateButtons)
    MenuStatBmpArray* m_pBoatIcon;  // +0x290  0x27c50001  Sg00.tga (10 frames) at 400,412, shown and hidden with m_pBoatPicture (UpdateButtons)
    MenuItem* m_pBoatIconText;      // +0x294  0x69000030  its text (string 0x20), shown and hidden with it
};
