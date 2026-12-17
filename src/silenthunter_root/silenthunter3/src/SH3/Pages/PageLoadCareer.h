// PageLoadCareer.h -- the "Page Load_Career" menu page (id 0x17000000): the patrols and
// saves of the current career.  Names reconstructed.  Image: sh3.exe.
#pragma once
#include "menucontrols.h"         // ../Menubase/ via /I
#include "PageReplay.h"           // CReplayList: the entry list

// One line of the list (0x18 bytes, vtable 0x5230f8).
struct CCareerEntry : public sAutoList {
    CCareerEntry(int patrol, int a, int b) : sAutoList(NULL)
    {
        m_patrol = patrol;
        m_type = a;
        m_saveIdx = b;
    }
    virtual ~CCareerEntry() {} virtual unsigned int GetClassID() { return 0xffffffff; } virtual bool IsKindOf(unsigned int id) { return id == 0xffffffff || sVirtual::IsKindOf(id); }   // vftable 0x5230f8 slots 1/2: folded 0x4b7940 / 0x456ee0, as CReplayEntry (PageReplay.h)
    int m_patrol;                  // +0x0c  patrol index (0-based)
    int m_type;                     // +0x10  entry type: 0 completed, 1 in progress, 2 career end, 3 save game, 6 war over
    int m_saveIdx;                  // +0x14  save index for type 3, else -1
};

class CPageLoadCareer : public MenuPage {
public:
    CPageLoadCareer(MenuItem* parent, const char* name);
    virtual ~CPageLoadCareer() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void DeletePatrolRecords(int career, int from, int to);
    void DeletePatrolFolders(int from);
    void UpdateInfo();
    void FillList();
    void ShowLoadError();

    MenuItem* m_backButton;         // +0x108  0x1700001c
    MenuItem* m_backHighlight;      // +0x10c  0x1700001d
    MenuItem* m_pageName;           // +0x110  0x17000008  "SAVED CAREER"; looked up only
    MenuListBox* m_list;            // +0x114  0x1700000a
    char m_patrolLines[100][0x100]; // +0x118  list texts: the patrol records
    char m_curLines[100][0x100];    // +0x6518  the patrol in progress (Patrols_0.cfg)
    char m_saveLines[100][50][0x100];   // +0xc918  the saves of each patrol
    MenuButton* m_loadSaveButton;   // +0x145118  0x17000005 loads the selected save (Message)
    char m_infoText[0x1400];        // +0x14511c
    MenuItem* m_info;               // +0x14651c  0x1700000c
    MenuControl* m_awardsButton;    // +0x146520  0x17000007 -> "Page Awards" (0x12000000)
    MenuControl* m_logButton;       // +0x146524  0x17000001 -> the patrol log (0x35000000)
    MenuButton* m_load;             // +0x146528  0x17000002
    CReplayList m_entries;          // +0x14652c
    MenuItem* m_date;               // +0x146534  0x17000003
    char m_dateText[0x34];          // +0x146538
};
