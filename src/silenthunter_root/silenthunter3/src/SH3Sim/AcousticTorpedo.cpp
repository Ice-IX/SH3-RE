// AcousticTorpedo.cpp - amun_AcousticTorpedo, the acoustic homing torpedo (FITTED file name; the
// runtime class name "amun_AcousticTorpedo", its description and the property name are attested).
// TU 28 of the map in re/docs/sh3sim.md: 0x10023580-0x100236af (the region after it,
// 0x100236b0-0x1002576f, holds the ammunition and AI net classes' members and the stream helpers;
// not written).  The class is declared in Torpedo.h.  Member names FITTED.
//
// Image: SH3Sim.act.  In game terms: the acoustic homing torpedo (T_V).  This file holds only its
// class and Init: the straight (unguided) run is at least 400 m; m_f124 (default 700) becomes
// (3 / m_f124)^2 and m_f128 / m_f12C (0.1 / 0.2) are kept, their roles in the homing are not
// identified in the reconstructed code (the class does not override the steering slot vf29).
#include "Torpedo.h"

inline float SimSqr(float x) { return x * x; }   // FITTED

static amun_AcousticTorpedoClass s_AcousticTorpedoClass;

// (inline members of Torpedo.h emitted in the Torpedo object in the original; our link emits them here)
// FUNCTION: SH3SIM 0x10020ed0 amun_AcousticTorpedo::GetClassID
// FUNCTION: SH3SIM 0x10020ee0 amun_AcousticTorpedo::IsKindOf
// FUNCTION: SH3SIM 0x10020f30 amun_AcousticTorpedo::Clone
// FUNCTION: SH3SIM 0x10020fa0 amun_AcousticTorpedoClass::CreateInstance

// FUNCTION: SH3SIM 0x10023580
amun_AcousticTorpedoClass::amun_AcousticTorpedoClass()
{
    ExportClass("amun_AcousticTorpedo", "AcousticTorpedo Controller.", (RuntimeCategory)1001,
        new CCopyProp("straight_run", "float", "Torpedo's straight run distance [m].", (void *)0x120, 4, 0));
}

// FUNCTION: SH3SIM 0x100235f0 ??_Gamun_AcousticTorpedo@@UAEPAXI@Z

// FUNCTION: SH3SIM 0x10023620
sRuntimeClass *amun_AcousticTorpedo::GetRuntimeClass()
{
    return &s_AcousticTorpedoClass;
}

// FUNCTION: SH3SIM 0x10023630
int amun_AcousticTorpedo::Init()
{
    int r = amun_Torpedo::Init();
    if (r)
        return r;
    m_fStraightRun = SimMax(m_fStraightRun, 400.0f) * 0.1f;
    m_f130 = 0;
    m_f124 = SimSqr(3.0f / SimMax(m_f124, 1.0f));
    return 0;
}
