// MisContacts_views.h -- the views shared by MisContacts.cpp, MisTargeting.cpp (each had its own copy). Only the members used.
#ifndef MISSION_MISCONTACTS_VIEWS_H
#define MISSION_MISCONTACTS_VIEWS_H

struct SOwner {
    char _a[8];
    unsigned short m_wHour;         // +08 (the owner is the game time, a SYSTEMTIME)
    unsigned short m_wMinute;       // +0a
};

struct SUnitDesc {
    char _a[8];
    char* m_szClass;                // +08
};

#include "MisFight.h"           // CCrewAIConfig::GetCannonSelectionRange 0x4c1440 / GetAAGunsSelectionRange 0x4c1450

struct SViewCtl : public sRuntimeInstance {
    char _18[0x1c - 0x18];
    int m_nView;                    // +1c
};

// The bits of the unit list used by the picking code.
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

struct STerrain {
    virtual void _v00(); virtual void _v01();
    virtual void GetHeights(double x, double z, float* h0, float* h1, float* h2, float* h3);    // +08
};

struct SMissionScene {
    char _a[0x08];
    STerrain* m_pTerrain;           // +08
};

#endif
