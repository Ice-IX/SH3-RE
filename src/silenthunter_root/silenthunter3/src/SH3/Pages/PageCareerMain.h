// PageCareerMain.h -- "Page career main" (id 0x64000000).
// Image: sh3.exe.  New-career settings: name, start year, flotilla and base on the map.
// m_flotBitmap / m_flotLabel / m_flotBase / m_flotBoat are indexed by flotilla (id - 0x386): bitmap (PosBitmap),
// flotilla label (PosFlot), base button (PosBase) and boat picture (PosSubm), flotillas.cfg.
#pragma once
#include "PagesC_ext.h"

class CPageCareerMain : public MenuPage {
public:
    CPageCareerMain(MenuItem* parent, const char* name);
    virtual ~CPageCareerMain() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);   // 0x44fe50, pending
    virtual void ResetAlpha();                                       // 0x450510, pending
    virtual void Refresh();
    virtual void SaveScrollOrigin();                                 // 0x44eaf0, pending
    virtual void OnOpen();
    void UpdateSubType();                                            // 0x44ed30
    void HideDuplicateFlotillas();                                   // 0x44ee70
    void PlaceFlotilla(int id, CIniFile* ini, int base);             // 0x44f060
    void UpdateFlotillas(bool fill);                                 // 0x44f700
    void UpdateBase();                                               // 0x44fce0

    MenuButton* m_startButton;  // +0x108  0x64000005 (Type=1032 Button)  "Start" (string 4010; also m_buttons[4])
    MenuItem* m_buttons[5];     // +0x10c  0x64000001..0x64000005
    MenuItem* m_name;           // +0x120  0x64000010
    MenuItem* m_rank;           // +0x124  0x64000011
    char m_title[0x100];        // +0x128  "<rank>: <name>" (m_name's text)
    MenuEditBox* m_nameEdit;    // +0x228  0x64000006
    int m_unused_22c;           // +0x22c  nothing reads or writes it (all modules; the class functions)
    bool m_nameEdited;          // +0x230  the name edit box was opened (0xaaaa0008)
    MenuListBox* m_flotillaList; // +0x234  0x64000012  the flotillas of the year (m_flotillaIdx)
    MenuListBox* m_yearList;    // +0x238  0x64000009  the start years (m_yearIdx)
    MenuListBox* m_modeList;    // +0x23c  0x64000013  strings 0x3ca.. "Casual" / "Historic" / "Custom"; hidden
    MenuItem* m_backButton;     // +0x240  0x64000007
    MenuItem* m_backHighlight;  // +0x244  0x6400000a
    MenuItem* m_flotBitmap[8];  // +0x248  0x6400000d..f, 0x64000014..18 (flotilla id - 0x386)
    MenuItem* m_flotLabel[8];   // +0x268  0x64000019..
    MenuItem* m_flotBase[8];    // +0x288  0x64000021..  flotilla buttons (flotilla id - 0x386)
    MenuItem* m_yearText;       // +0x2a8  0x6400000b
    MenuItem* m_flotillaText;   // +0x2ac  0x6400000c
    MenuItem* m_flotBoat[8];    // +0x2b0  0x64000029..
};
