// PageReplay.h -- the "Page Replay" menu page (0x1b000000): the list of saved replays
// (*.rep under <data>/Replays and the player directory).  Names reconstructed.  sh3.exe.
#pragma once
#include "menucontrols.h"

// One replay file found by CPageReplay::ScanDir.
struct CReplayEntry : public sAutoList {
    CReplayEntry(const char* dir, const char* name, int type, sAutoList** list);
    virtual ~CReplayEntry() {}
    virtual unsigned int GetClassID() { return 0xffffffff; }   // folded 0x4b7940 (vtable 0x523a60 slot 1)
    virtual bool IsKindOf(unsigned int id) { return id == 0xffffffff || sVirtual::IsKindOf(id); }   // folded 0x456ee0 (slot 2)
    char m_dir[0x400];              // +0x00c
    char m_name[0x100];             // +0x40c
    int m_type;                     // +0x50c  0: data/Replays, 1: player directory
};

// The entries, in list order.
sAutoList** GetListTail(sAutoList** pp);   // 0x4b7950 (Mission/Logging.cpp)
struct CReplayList {
    int m_count;
    CReplayEntry* m_head;
    CReplayList() { m_head = NULL; m_count = 0; }
    ~CReplayList()
    {
        while (m_head)
            delete m_head;
    }
    void Clear()
    {
        while (m_head)
            delete m_head;
        m_count = 0;
    }
    void Add(CReplayEntry* e)       // appends e (TNodeList<>::Add, PageUboat.h)
    {
        e->Link(GetListTail((sAutoList**)&m_head));
        m_count++;
    }
    CReplayEntry* Get(int i);       // 0x471420
    void Remove(int i);             // 0x456fb0 (TNodeList<>::Remove, emitted by PageUboat.cpp)
};

class CPageReplay : public MenuPage {
public:
    CPageReplay(MenuItem* parent, const char* name);
    virtual ~CPageReplay() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void ScanDir(const char* dir, int depth, int type);
    void LoadList();

    MenuItem* m_backButton;         // +0x108  0x1b00001c
    MenuItem* m_backHighlight;      // +0x10c  0x1b00001d
    MenuItem* m_pageName;           // +0x110  0x1b000008  "REPLAY"; looked up only
    MenuButton* m_play;             // +0x114  0x1b000002
    MenuButton* m_delete;           // +0x118  0x1b000001
    MenuListBox* m_listBox;         // +0x11c  0x1b000004
    CReplayList m_entries;          // +0x120
};
