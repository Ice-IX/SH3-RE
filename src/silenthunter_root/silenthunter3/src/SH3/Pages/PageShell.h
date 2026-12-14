// PageShell.h -- "Page shell" (id 0x01000000, 0x550 bytes): the deck gun / flak ammunition
// page.  Implemented in PageShell.cpp (0x4107c0-0x41288f); names are reconstructed.
// Part of sh3.exe.
#pragma once

#include <windows.h>
#include "../../Kernel/Kernel.h"
#include "menucontrols.h"
class amun_Torpedo;    // Sim/Torpedo.h

// An ammunition slot shown on the page (+0x170, 0x10 bytes).
struct CShellSlot {
    int m_type;                 // +0x00  -1: empty, else kind + group * 4
    int m_kind;                 // +0x04  ammunition kind (0 AP, 1 HE, 2 AA, 3 SS)
    int m_group;                // +0x08  gun group (picture)
    int m_shells;               // +0x0c  shells in this box
};

// An ammunition stock (+0x288, 0x14 bytes): the gun on one mount.
struct CShellStock {
    int m_count[4];             // +0x00  shells per kind
    int m_type;                 // +0x10  gun id, -1 none
};

// A row of ammunition counters (+0x300, 0x1c bytes): totals of one gun id.
struct CShellRow {
    int m_count[4];             // +0x00  shells per kind
    int _10[2];                 // +0x10
    int m_max;                  // +0x18  box size (MaxAmmoPerSlot)
};

class unit_Ship;   // Sim/Hydro.h
class CPageShell : public MenuPage {
public:
    CPageShell(MenuItem* parent, const char* name);                 // 0x410820
    virtual ~CPageShell() {} virtual void Draw(void* cam);          // ??_G 0x411910; Draw == CPageTDC::Draw (0x47fab0, ICF)
    virtual int Message(int msg, unsigned int a, unsigned int b);   // 0x412770
    virtual void Action(float dt);                                  // 0x4119a0
    virtual void ResetAlpha();                                      // 0x4109a0
    virtual void Refresh();                                         // 0x411950
    virtual void SaveScrollOrigin();                                // 0x410860  (finds the controls)
    virtual void OnOpen();                                          // 0x411030

    void LoadLayout();                                              // 0x4109f0
    void InitGuns();                                                // 0x411190 (Game.cpp 0x402ad0)
    void HideInfo();                                                // 0x4118d0
    void ShowInfo(MenuStatBmpArray* item, int type, bool stock, int a4, int a5, int a6);  // 0x412560

    MenuItem* m_pTorpedoButton; // +0x108  0x01000003
    MenuStatBmpArray* m_10c;    // +0x10c  0x01000002
    MenuItem* m_110;            // +0x110  0x01010003
    MenuStatBmpArray* m_114;    // +0x114  0x01010002
    MenuItem* m_118;            // +0x118  0x01010001
    MenuItem* m_11c;            // +0x11c  0x01000004
    MenuItem* m_120[4];         // +0x120  0x01030005..
    MenuStatBmpArray* m_pShellIcons[16]; // +0x130  0x01020001..
    CShellSlot m_iconSlots[16]; // +0x170
    MenuStatBmpArray* m_pStockButtons[4]; // +0x270  0x01030001..
    int m_roomCfgIdx;           // +0x280  room configuration index
    unit_Ship* m_pBoat;         // +0x284  the player's boat (its guns: m_pWeapons)
    CShellStock m_stocks[6];    // +0x288  per mount type 0..5
    CShellRow m_gunTotals[11];  // +0x300
    char m_infoText[0x100];     // +0x434  info text
    MenuItem* m_534[7];         // +0x534  0x01000005..
};
