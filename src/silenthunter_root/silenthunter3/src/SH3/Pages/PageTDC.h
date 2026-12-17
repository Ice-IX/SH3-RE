// PageTDC.h -- "Page TDC" (id 0x3b000000): the torpedo tubes / salvo panel.
// Part of sh3.exe; code in PageTDC.cpp.
#pragma once
#include "menucontrols.h"

class CPageTDC : public MenuPage {
public:
    CPageTDC(MenuItem* parent, const char* name);
    virtual ~CPageTDC() {}
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual void OnOpen();

    void UpdateTubes(float dt);
    bool OnTubeButton(unsigned int id);
    void LoadSalvos();
    void UpdateMode(float dt);
    bool OnTubeCheck(unsigned int id);

    MenuStatBmpArray* m_tubeLight[6];   // +0x108  0x3b010001+i  tube lamp (0 / 1 / 2 ready)
    MenuStatBmpArray* m_tubeSel[6];     // +0x120  0x3b010011+i  selection frame
    MenuStatBmpArray* m_lockLight[3];   // +0x138  0x3b0d0009, 0x3b0f0009, 0x3b100009
    MenuCheckBox* m_tubeCheck[6];       // +0x144  0x3b140001+i  pattern settings of the tube
    MenuCheckBox* m_lock;               // +0x15c  0x3b1b0001  TDC lock
    int m_unused_160;  // +0x160  nothing reads or writes it (all modules; the class functions)
    MenuItem* m_modeItem[2];            // +0x164  0x3b020000, 0x3b030000  dial groups
    int m_mode;                         // +0x16c  which dial group is shown
    int m_auto;                         // +0x170  1: TDC not in manual speed mode
    char m_unused_174;  // +0x174  nothing reads or writes it
    char m_salvo[8][0x20];              // +0x175  salvo captions
    // (The constructor clears m_salvo[1..8][0], i.e. one entry past the end; as in sh3.exe.)
};
