// MisFight_inlines.h -- small inline helpers shared by the three files of the old MisFight.cpp (MisFight.cpp,
// CrewAI.cpp, ContactSettings.cpp), included where the first of them stood.  Needs SAirStrikeState first.
#ifndef MISSION_MISFIGHT_INLINES_H
#define MISSION_MISFIGHT_INLINES_H

static __forceinline void AirStrikeFoldPin(SAirStrikeState* s, bool b) { if (b) s->m_nAirTimer = 0; }
// FITTED (codegen-recipes item 80): a folded inline with a constant bool argument keeps the constant loops of UpdateAirStrikes rolled, as
// sh3.exe's 3-iteration sideShare loop (0x4bf9e7..0x4bf9fa) with its kept zero stores (0x4bf978..); the call emits no code.
inline void Zero3(float* v) { v[0] = v[1] = v[2] = 0; }
__forceinline float ClampET(float v, float lo, float hi) { if (v < lo) return lo; if (v > hi) return hi; return v; }   // FITTED stand-in for the inlined Clamp 0x4c0700 (defined after this function here)

#endif
