// AIShipParts.h - the ship AI commander's hunt groups and the base of its orders (SH3Sim; defined in AIShip.cpp,
// here also for sh3.exe's mod API, which reads a ship's group and current order: ModApi/ModGame.cpp GetAIState).
#ifndef SIM_AISHIPPARTS_H
#define SIM_AISHIPPARTS_H
#include "AICmdr.h"

// A group of ships on one task (cmdr_AIShip +0x160 owns them, +0x164 is the one this ship
// follows): its kind (2..4), a timer, a link, the group's contact and its members (the followers'
// +0x150 entries).  0x108 bytes, vftable 0x10036c20.   // our name and member names
class CAIShipGroup : public sAutoList
{
public:
    int           m_nType;                  // +0x0C  0 none
    float         m_fTime;                  // +0x10  3600 s
    CSimLink      m_Link;                   // +0x14
    CAIPoint      m_Point;                  // +0x58  the group's contact
    float         m_fSinceRefresh;          // +0x100 since the contact was last refreshed
    SSimAutoList *m_pMembers;               // +0x104

    CAIShipGroup(sAutoList **list) : sAutoList(list), m_Point(0)
    {
        m_nType = 0;
        m_fTime = 3600.0f;
        m_fSinceRefresh = 0;
        m_pMembers = 0;
    }
    virtual ~CAIShipGroup() { Clear(); }
    void Clear();      // 0x10019080
    void Merge(CAIPoint *p);                // 0x10019130
    bool Update(float dt);                  // 0x10019210
};

// The orders of a ship (cmdr_AIShip +0x14C, run in order by Navigate/AvoidCollisions): 1 go to a position, 2 hold
// a position (search), 3 turn away, 4 wait, 5 zigzag.  Their dtors are trivial (??_G 0x10019320,
// the ICF survivor of the SSimAutoList family).   // our names
class CAIShipOrder : public sAutoList
{
public:
    int    m_nType;                         // +0x0C
    CAIShipOrder() : sAutoList(0) {}
};

#endif // SIM_AISHIPPARTS_H
