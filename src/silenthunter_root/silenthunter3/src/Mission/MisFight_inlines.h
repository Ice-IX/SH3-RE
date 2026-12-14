// MisFight_inlines.h -- small inline helpers shared by the three files of the old MisFight.cpp (MisFight.cpp,
// CrewAI.cpp, ContactSettings.cpp), included where the first of them stood.  Needs CMisUnitsConfig first.
#ifndef MISSION_MISFIGHT_INLINES_H
#define MISSION_MISFIGHT_INLINES_H

static inline void AirStrikeFoldPin(CMisUnitsConfig* s, bool b) { if (b) s->m_nAirTimer = 0; }
// (UpdateAirStrikes calls it with false: no effect.)
inline void Zero3(float* v) { v[0] = v[1] = v[2] = 0; }
__forceinline float ClampET(float v, float lo, float hi) { if (v < lo) return lo; if (v > hi) return hi; return v; }   // the inlined Clamp 0x4c0700; __forceinline keeps 1.4b's float rounding on x86 (a float returned in st(0) would otherwise stay unrounded); not needed on x64

#endif
