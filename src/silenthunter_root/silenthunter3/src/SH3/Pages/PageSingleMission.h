// PageSingleMission.h -- the "Page single mission" menu page (0x4543d0-0x454e20).
// Image: sh3.exe.  Mission folder list, briefing and player boat choice; see PageSingleMission.cpp.
#pragma once
#include "menucontrols.h"         // ../Menubase/ via /I

// The list of a mission's player units (class of the TU before 0x4708e0, worker E).
struct CMissionUnitList {
    int m_0;
    void* m_head;
    CMissionUnitList() { m_head = NULL; m_0 = 0; }
    ~CMissionUnitList() { while (m_head) delete (sAutoList*)m_head; }   // 0x4708c0: identical COMDAT, ICF-folded into ~CReplayList (PageReplay.h); the entries are sAutoList nodes that unlink themselves
};

class CPageSingleMission : public MenuPage {
public:
    CPageSingleMission(MenuItem* parent, const char* name);
    virtual ~CPageSingleMission() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void SelectLastFolder();
    void FillFolderList();
    void LoadMission();

    char m_desc[10000];             // +0x108   mission briefing
    MenuItem* m_start;              // +0x2818  0x66000002
    MenuItem* m_281c;               // +0x281c  0x66000007
    MenuItem* m_descText;           // +0x2820  0x66000003
    MenuItem* m_2824;               // +0x2824  0x66000001
    MenuListBox* m_folders;         // +0x2828  0x66000004
    MenuListBox* m_units;           // +0x282c  0x66000006
    CMissionUnitList m_unitList;    // +0x2830
    MenuItem* m_backButton;         // +0x2838  0x6600001c
    MenuItem* m_backHighlight;      // +0x283c  0x6600001d
    MenuItem* m_2840;               // +0x2840  0x66000009
    MenuItem* m_realism;            // +0x2844  0x6600000a
    char m_realismText[0x34];       // +0x2848
    MenuItem* m_287c;               // +0x287c  0x6600000b
    char m_path[0x104];             // +0x2880  data/SingleMissions/<language>/
};
