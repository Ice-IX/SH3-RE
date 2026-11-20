// PageTransfer.h -- the "Page Transfer" menu page (id 0x15000000): the flotillas the
// player can transfer to.  Names reconstructed.  Image: sh3.exe.
#pragma once
#include "menucontrols.h"         // ../Menubase/ via /I

class CPageTransfer : public MenuPage {
public:
    CPageTransfer(MenuItem* parent, const char* name);
    virtual ~CPageTransfer() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    bool CanTransfer();
    void FillFlotillas();

    int m_ids[8];                   // +0x108  string ids of the flotillas (-1: none)
    MenuStatBmpArray* m_icons[8];   // +0x128  0x15000003..
    MenuItem* m_marks[8];           // +0x148  0x15000017..
    MenuCheckBox* m_buttons[8];     // +0x168  0x1500000b..
    char m_names[8][50];            // +0x188
    int m_sel;                      // +0x318
    MenuControl* m_transfer;        // +0x31c  0x15000013
    MenuItem* m_selText;            // +0x320  0x15000014
    char m_selName[0x400];          // +0x324
    MenuItem* m_backButton;         // +0x724  0x15000015
    MenuItem* m_backHighlight;      // +0x728  0x15000016
    MenuItem* m_status[8];          // +0x72c  0x1500001f..
    char m_statusText[8][50];       // +0x74c
    MenuItem* m_date;               // +0x8dc  0x15000027
    char m_dateText[0x34];          // +0x8e0
};
