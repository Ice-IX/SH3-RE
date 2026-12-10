// UnitEntry.h -- the unit list of the player boat's view (CPlayerBoatCtl::GetUnitEntries, slot 0x50; the
// sensors' GetUnits / GetAllUnits): its entries and the parts of their objects the picking and the sensors read.
#ifndef MISSION_UNITENTRY_H
#define MISSION_UNITENTRY_H

class CUnit;

// The unit's controller (Sensors.cpp sees it as its SSubController): its heading vector.
struct SUnitMotion {
    char _a[0xf4];
    float m_dir[3];                 // +f4
};

struct SUnitEntryObj {
    char _a[0x84];
    SUnitMotion* m_pMotion;         // +84
    char _b[0xa4 - 0x88];
    CUnit* m_pUnit;                 // +a4
};

struct SUnitEntry {
    void* _vt;
    SUnitEntry* m_pNext;            // +04
    char _a[0x0c - 0x08];
    SUnitEntryObj* m_pObject;       // +0c
};

#endif
