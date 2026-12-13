// SubTypeList.h -- the submarine type list of the mission pages (code in MapTools.cpp: Fill 0x4a9d50).
#ifndef MENU_SUBTYPELIST_H
#define MENU_SUBTYPELIST_H

#include <string.h>
#include "../Kernel/Kernel.h"
class CSubTypeListCtl;
class CMission;

// A sub type entry (vtable 0x529408, 0x48 bytes): type, year and the boat name.  GetClassID and
// IsKindOf are the shared folded copies (0x4b7940, 0x456ee0), as PageUboat.h's list entries.
struct CSubTypeItem : sAutoList {
    CSubTypeItem(int type, int year, const char* name) : sAutoList(0)
    {
        m_type = type;
        m_year = year;
        strcpy(m_name, name);
    }
    virtual ~CSubTypeItem() {}
    virtual unsigned int GetClassID() { return 0xffffffff; }
    virtual bool IsKindOf(unsigned int id) { return id == 0xffffffff || sVirtual::IsKindOf(id); }
    int m_type;                         // +0x0c
    int m_year;                         // +0x10
    char m_name[0x34];                  // +0x14
};

// The list (the boat choice of PageNetSession and PageSingleMission): a count and the entries, which unlink themselves
// when deleted.  Clear and Get are PageNetSession.cpp's (sh3.exe: ICF-folded into 0x456f80 / 0x471420, the copies of
// PageUboat.h's TNodeList and PageReplay.h's CReplayList); the destructor is folded into ~CReplayList (0x4708c0).
struct CSubTypeList {
    int m_count;                        // +0x00
    CSubTypeItem* m_head;               // +0x04
    CSubTypeList() { m_head = 0; m_count = 0; }
    ~CSubTypeList() { while (m_head) delete m_head; }
    void Clear();
    CSubTypeItem* Get(int i);
    void Fill(CSubTypeListCtl* list, CMission* mission);
};

#endif
