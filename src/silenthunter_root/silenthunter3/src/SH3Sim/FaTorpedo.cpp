// FaTorpedo.cpp - amun_FaTorpedo, the ladder-running torpedo (our file name; the runtime class
// name "amun_FaTorpedo", its description and the property names are attested).  TU 27 of the map
// in re/docs/sh3sim.md: 0x100232b0-0x1002357f.  The class is declared in Torpedo.h (its inline
// members are emitted with the Torpedo object).  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: the FAT ladder-running torpedo, a pattern runner (it reuses
// amun_LuTorpedo's steering) whose legs are always at 90 deg to the base course, whose base course
// can only be +-90 deg (left/right ladder), and whose leg length is one of the "Ladder" list values
// (default 800 m and 1600 m: short or long legs), the one nearest to the requested length.
#include "Torpedo.h"
#include <math.h>

static amun_FaTorpedoClass s_FaTorpedoClass;

// (inline members of Torpedo.h emitted in the Torpedo object in the original; our link emits them here)
// FUNCTION: SH3SIM 0x10020dc0 amun_FaTorpedo::Set128
// FUNCTION: SH3SIM 0x10020e00 amun_FaTorpedo::Set130
// FUNCTION: SH3SIM 0x10020e10 amun_FaTorpedo::GetClassID
// FUNCTION: SH3SIM 0x10020e20 amun_FaTorpedo::IsKindOf
// FUNCTION: SH3SIM 0x10020e70 amun_FaTorpedo::Clone
// FUNCTION: SH3SIM 0x10020ea0 amun_FaTorpedoClass::CreateInstance

// FUNCTION: SH3SIM 0x100232b0
amun_FaTorpedoClass::amun_FaTorpedoClass()
{
    ExportClass("amun_FaTorpedo", "FaTorpedo Controller.", (RuntimeCategory)1001,
        new CListProp("Ladder", "The torpedo's ladder settings.", (void *)offsetof(amun_FaTorpedo, m_pLegs), (void *)offsetof(amun_FaTorpedo, m_nLegs), 4,
            new CGroupProp("", "", 0,
                new CCopyProp("leg_length", "float", "The ladder's leg length [m].", 0, 4, 0), 0), 0));
}
ENG_ASSERT_OFFSET(amun_FaTorpedo, m_pLegs, 0x140);
ENG_ASSERT_OFFSET(amun_FaTorpedo, m_nLegs, 0x13c);

// FUNCTION: SH3SIM 0x100233a0 ??0amun_FaTorpedo@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
amun_FaTorpedo::amun_FaTorpedo(sRuntimeInstance **list, sObject *owner) : amun_LuTorpedo(list, owner)
{
    m_nType = 1;
    m_f128 = 90.0f;
    m_f130 = 90.0f;
    m_nLegs = 2;
    m_pLegs = (float *)EngAlloc(8, 0, 0);
    m_pLegs[0] = 800.0f;
    m_pLegs[1] = 1600.0f;
}

// FUNCTION: SH3SIM 0x10023400 ??_Gamun_FaTorpedo@@UAEPAXI@Z

// FUNCTION: SH3SIM 0x10023450 ??0amun_FaTorpedo@@QAE@AAV0@@Z
amun_FaTorpedo::amun_FaTorpedo(amun_FaTorpedo &other) : amun_LuTorpedo(other)
{
    m_nLegs = other.m_nLegs;
    unsigned int size = m_nLegs * 4;
    float *src = other.m_pLegs;
    if (src && size) {
        float *p = (float *)EngAlloc(size, 0, 0);
        memcpy(p, src, size);
        m_pLegs = p;
    } else
        m_pLegs = 0;
}

// FUNCTION: SH3SIM 0x100234c0
sRuntimeClass *amun_FaTorpedo::GetRuntimeClass()
{
    return &s_FaTorpedoClass;
}

// The leg length: snapped to the nearest "Ladder" entry (metres).
// FUNCTION: SH3SIM 0x100234d0
void amun_FaTorpedo::Set12C(float v)
{
    float best = 3.402823466e+38f;
    m_f12C = 0;
    for (int i = 0; i < m_nLegs; i++) {
        float d = (float)fabs(v - m_pLegs[i]);
        if (d < best) {
            best = d;
            m_f12C = m_pLegs[i];
        }
    }
}

// FUNCTION: SH3SIM 0x10023530
int amun_FaTorpedo::Load(char *data, int size)
{
    int r = amun_Torpedo::Load(data, size);
    Set12C(0);
    return r;
}
