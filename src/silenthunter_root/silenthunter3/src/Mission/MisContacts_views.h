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
#include "UnitEntry.h"   // SUnitMotion, SUnitEntryObj, SUnitEntry

#endif
