// SubTypeList.h -- the submarine type list of the mission pages (code in MapTools.cpp: Fill 0x4a9d50).
#ifndef MENU_SUBTYPELIST_H
#define MENU_SUBTYPELIST_H

struct CSubTypeItem;
class CSubTypeListCtl;
class CMission;

struct CSubTypeList {
    int m_count;                        // +0x00
    CSubTypeItem* m_head;               // +0x04
    void Fill(CSubTypeListCtl* list, CMission* mission);
};

#endif
