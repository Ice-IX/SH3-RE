// SimExternalData.h - inline helpers shared by SimData clients.  The name is original: sh3.exe
// holds the __FILE__ string "e:\ubi_projects\silenthunter_root\silenthunter3\src\simdata\SimExternalData.h".
//
// SimData.h includes it with a path relative to the includer (#include "SimExternalData.h"),
// which is what produces the lowercased absolute directory in __FILE__.  Anything else the
// original header contained is unknown.
//
// Every copy of StrDup in sh3.exe passes __LINE__ 112 to EngAlloc (out of line at 0x403e00;
// inlined at 0x467dac, 0x467dfc, 0x4bd1d4, 0x4bd38c, 0x4bd67e, 0x4bf180, 0x50d594, 0x50d5ec).
#ifndef SIMDATA_SIMEXTERNALDATA_H
#define SIMDATA_SIMEXTERNALDATA_H

#include <string.h>

#ifndef KERNEL_EXPORTS
__declspec(dllimport) void *EngAlloc(unsigned int size, char const *file, int line);
#endif

// Unit type ranges (EUnitType values): surface ships 0..13, submarines 100..104, aircraft
// 200..203, land units 300..306, ordnance 400..408 (105/203/306/408 close the ranges).
// SimData.dll keeps some of these out of line (COMDATs: IsAirType 0x1000d5e0,
// IsRangeEndType 0x1000d600, GetTypeCategory 0x1000d630, IsOrdnanceType 0x100065f0).
#ifdef SIMDATA_EXPORTS
inline bool IsSubmarineType(int t) { return t >= 100 && t <= 104; }
inline bool IsSurfaceType(int t) { return t >= 0 && t <= 13; }
inline bool IsLandType(int t) { return t >= 300 && t <= 306; }
inline bool IsAirType(int t) { if (t >= 200 && t <= 203) return true; return false; }
inline bool IsOrdnanceType(int t) { if (t >= 400 && t <= 408) return true; return false; }
#else   // sh3.exe: PageMuseum.cpp defines these out of line (0x4672e0..0x467360); a second
        // (inline, selection-ANY) definition in another object is LNK2005 against its copies
bool IsSubmarineType(int t);
bool IsSurfaceType(int t);
bool IsLandType(int t);
bool IsAirType(int t);
bool IsOrdnanceType(int t);
#endif
inline bool IsRangeEndType(int t) { if (t == 105 || t == 203 || t == 306 || t == 408) return true; return false; }

// Sort category of a unit type: 0 ships, 1 submarines, 2 aircraft, 3 land, 4 ordnance.
inline int GetTypeCategory(int t)
{
    if (IsSubmarineType(t))
        return 1;
    if (IsSurfaceType(t))
        return 0;
    if (IsLandType(t))
        return 3;
    if (IsAirType(t))
        return 2;
    if (IsOrdnanceType(t))
        return 4;
    return IsRangeEndType(t) ? 6 : 5;
}

// Name hash used to speed up the platform/roster searches.
inline long HashName(char const *s)
{
    long h = 0;
    while (*s)
        h = h * 33 + *s++;
    return h;
}

// Heap copy of a C string (0 for a null pointer).  The line passed to EngAlloc is the literal 112, the __LINE__
// of the original header that every copy in 1.4b passes (see the top; SIMDATA 0x1000a519 in
// CMission::AddUnitsToGroupFromRandomEntry): only the allocation's debug tag, which nothing reads, but the
// differentials compare it (TEST_DECISIONS.md item 20; this file's own __LINE__ here was 69).
inline char *StrDup(char const *s)
{
    if (!s)
        return 0;
    char *p = (char *)EngAlloc(strlen(s) + 1, __FILE__, 112);
    strcpy(p, s);
    return p;
}

// DLL view (SIMDATA_EXPORTS): the inline bodies of SimData.h's base classes, outside the
// precompiled header.
#if defined(SIMDATA_EXPORTS) && defined(SIMDATA_SIMDATA_H)
#ifndef SIMDATA_BASES_INLINE_IN_TU   // MissionObjects.cpp defines these in place
inline CTypeID::~CTypeID() {}
inline CTypeID::CTypeID() { m_lTypeID = 0; }
inline CTypeID::CTypeID(CTypeID *o) { m_lTypeID = o->m_lTypeID; }
inline CEarthCoords::~CEarthCoords() {}
inline CEarthCoords::CEarthCoords() { m_dX = 0.0; m_dZ = 0.0; m_fY = 0.0f; }
inline CEarthCoords::CEarthCoords(CEarthCoords *o) : CTypeID(o) { m_dX = o->m_dX; m_dZ = o->m_dZ; m_fY = o->m_fY; }
inline CMapPos::~CMapPos() {}
inline CMapPos::CMapPos() {}
inline CMapPos::CMapPos(CMapPos *o) : CEarthCoords(o) {}
#endif
// CMissEngineObj's: a dllexport inline member is emitted by every TU that sees its body, and the
// original has the only copies in RandomUnits.obj (0x10010360..), so only the TUs linked after
// it (Units.cpp: the CUnit/CUnitGroup ctors and dtors inline them) ask for them.
#if defined(SIMDATA_MISSENGINEOBJ_INLINE) && !defined(SIMDATA_MISSENGINEOBJ_INLINE_IN_TU)
inline CMissEngineObj::~CMissEngineObj() {}
inline CMissEngineObj::CMissEngineObj() { m_bSpawned = true; }
#endif
#endif

#endif // SIMDATA_SIMEXTERNALDATA_H
