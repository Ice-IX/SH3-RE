// MissionEngine.h - public interface of MissionEngine.dll (evolves a CMission's
// units/groups over time).  Original header name unknown (source: MissionEngine.cpp,
// whose __FILE__ ".\MissionEngine.cpp" is in the DLL).
// Imported by sh3.exe with __declspec(dllimport); MissionEngine.cpp builds the DLL with
// MISSIONENGINE_EXPORTS.  The whole DLL is reconstructed: see re/archive/docs/missionengine.md.
#ifndef MISSIONENGINE_MISSIONENGINE_H
#define MISSIONENGINE_MISSIONENGINE_H

#if _MSC_VER > 1000
#pragma once
#endif

#ifdef MISSIONENGINE_EXPORTS
#define MISSIONENGINE_API __declspec(dllexport)
#else
#define MISSIONENGINE_API __declspec(dllimport)
#endif
#ifndef ENG_STATIC_ASSERT   // compile-time checks usable by VC7.1 (no static_assert).  D10 (docs/modernization/STAGE3C_WORKPLAN.md): ENG_ASSERT_SIZE / _OFFSET = the in-memory x86 layout, checked on x86 only; ENG_ASSERT_ARCH(sizeof / offsetof, x86, x64) = checked on both (save / network / mod structures, our modules' interfaces)
#define ENG_CAT2_(a, b) a##b
#define ENG_CAT_(a, b) ENG_CAT2_(a, b)
#define ENG_STATIC_ASSERT(cond) typedef char ENG_CAT_(eng_static_assert_, __LINE__)[(cond) ? 1 : -1]
#define ENG_ASSERT_SIZE(type, size) ENG_STATIC_ASSERT(sizeof(void *) != 4 || sizeof(type) == (size))
#define ENG_ASSERT_OFFSET(type, member, off) ENG_STATIC_ASSERT(sizeof(void *) != 4 || offsetof(type, member) == (off))
#define ENG_ASSERT_ARCH(value, x86, x64) ENG_STATIC_ASSERT((value) == (sizeof(void *) == 4 ? (x86) : (x64)))
#endif

#include <stddef.h>
#include <windows.h>          // SYSTEMTIME

class CMission;               // SimData.dll
class CUnit;
class CUnitGroup;
class CRandomUnitGroup;
class CRandomUnitGroupInst;

// vtable: [0] Evolve (the destructor is not virtual).  The copy constructor and
// operator= are compiler-generated (exported because the class is).
class MISSIONENGINE_API CMissionEngine
{
public:
    // (MSVC pads the vfptr to 8 bytes because of the double member; +0x04 is never touched)
    CMission    *m_pMission;      // +0x08
    SYSTEMTIME   m_stStart;       // +0x0C mission start (Init)
    long         m_nStartDate;    // +0x1C yyyymmdd
    long         m_nStartTime;    // +0x20 hhmm
    SYSTEMTIME   m_stCurrent;     // +0x24 current in-game time
    long         m_nDate;         // +0x34 current date, yyyymmdd (sh3.exe MissionGenerator 0x4be820)
    long         m_nTime;         // +0x38 current time, hhmm
    long         m_nPrevDate;     // +0x3C date/time before the last Evolve
    long         m_nPrevTime;     // +0x40
    unsigned int m_nSeed;         // +0x44 random seed of the next Evolve (sh3.exe MisUnitsConfig 0x4bbac0)
    double       m_dTime;         // +0x48 seconds into the current hour
    float        m_fHours;        // +0x50 hours elapsed
    // called before a unit, a group (with each of its units first) or a random group
    // instance/group is deleted; set by sh3.exe MisUnitsConfig
    void (__cdecl *m_pfnUnitRemoved)(CUnit *unit);   // +0x54

    CMissionEngine();
    ~CMissionEngine();
    virtual void Evolve(float dt);                              // one step of dt game seconds

    void Init(CMission *mission, unsigned int seed);            // bind a mission, clock to its start, initial evolve
    void Clear();                                               // reset the clock
    void DoInitialEvolve();                                     // fast-forward units to the start time

private:
    void AdvanceTime(double dt);
    double GetInGameTime(long startDate, long startTime, long endDate, long endTime, double whileInside,
                         bool &entered, bool &left, bool &inside);
    void EvolveUnit(CUnit *unit, double dt);
    void EvolveGroup(CUnitGroup *group, double dt);
    void EvolveRandomGroup(CRandomUnitGroup *group, double dt);
    void EvolveRandomGroupInstance(CRandomUnitGroupInst *inst, CRandomUnitGroup *group, double dt);
    void EvolveObjects(double dt);
};
ENG_ASSERT_OFFSET(CMissionEngine, m_pMission, 0x08);
ENG_ASSERT_OFFSET(CMissionEngine, m_stCurrent, 0x24);
ENG_ASSERT_OFFSET(CMissionEngine, m_dTime, 0x48);
ENG_ASSERT_OFFSET(CMissionEngine, m_nDate, 0x34);
ENG_ASSERT_OFFSET(CMissionEngine, m_pfnUnitRemoved, 0x54);
ENG_ASSERT_SIZE(CMissionEngine, 0x58);

#endif // MISSIONENGINE_MISSIONENGINE_H
