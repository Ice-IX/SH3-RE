// crewai_extra.cpp - x_crewai: copies of the small sh3.exe functions the tested TUs call from TUs not built here
// (the same bodies, compiled with CrewAI.cpp's settings by the build's compiler):
//   RandomFloat      SH3/Pages/PageBarracks.cpp 0x417ee0
//   AddAngles        Mission/MissionGenerator.cpp 0x4bc400
//   IsSeaUnitClass   Menu/RadioReports.cpp 0x490920 (IsWarshipOrSubClass inlined)
// and for VS2022 only, the out-of-line callees CrewAI.cpp compiles in its own TU under VC7.1 (`#if _MSC_VER <
// 1900`) and takes from other TUs under VS2022: CEarthCoords::AngleTo and BearingTo (RadioReports.cpp),
// CEarthCoords::DistanceTo (SH3/Pages/CareerUtils.cpp).
#include "MissionBase.h"
#include <math.h>

float RandomFloat(float lo, float hi)
{
    if (lo >= hi)
        return hi;
    return (hi - lo) * (Random32() * 2.3283064365386963e-10) + lo;
}

float AddAngles(float a, float b)
{
    float r = a + b;
    while (r > 360.0f)
        r -= 360.0f;
    while (r < 0.0f)
        r += 360.0f;
    return r;
}

bool IsSeaUnitClass(int cls)
{
    if (((cls >= 0 && cls <= 13) || (cls >= 100 && cls <= 104)) || (cls >= 200 && cls <= 203))
        return true;
    return false;
}

#if _MSC_VER >= 1900
float CEarthCoords::AngleTo(CEarthCoords& to) { float a = (float)atan2(to.m_dX - m_dX, to.m_dZ - m_dZ) * 57.295776f; if (a < 0.0f) a += 360.0f; return a; }
float __cdecl BearingTo(CEarthCoords* from, float heading, CEarthCoords* to) { return AddAngles(from->AngleTo(*to), -heading); }
double CEarthCoords::DistanceTo(CEarthCoords& o) { double dx = m_dX - o.m_dX; double dz = m_dZ - o.m_dZ; float dy = m_fY - o.m_fY; return sqrt(dy * dy + dz * dz + dx * dx); }
#endif

// the stage-2 switches (Stability.cpp, STAB_EXE): the fixes on, every category B switch at its default (no ini)
extern "C" int __cdecl StabOn(void) { return 1; }
extern "C" int __cdecl StabSwitchRead(const char* name, int def) { (void)name; return def != 0; }
// StabOn() became a read of g_stabEnabled (Stability.h, 2026-11-29): on, as StabOn above
extern "C" volatile int g_stabEnabled = 1;
extern "C" int __cdecl StabEnabledRead(void) { return 1; }
