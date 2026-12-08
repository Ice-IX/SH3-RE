// LuTorpedo.cpp - amun_LuTorpedo, the pattern-running torpedo (our file name; the runtime
// class name "amun_LuTorpedo", its description and the property name are attested).  TU 26 of
// the map in re/docs/sh3sim.md: 0x10022ec0-0x100232af.  The class is declared in Torpedo.h (its
// inline members are emitted with the Torpedo object).  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: the LUT pattern-running torpedo.  It runs straight for
// "straight_run" metres (default 2500; 0 means twice the torpedo's range, i.e. never), turns onto a
// base course set by the player (m_f128, relative to the launch heading), and then zig-zags in legs
// of m_f12C metres (default 800) whose courses are the base course +- m_f130 (default 90 deg), turning
// with the tighter pattern radius m_f120 (105 m instead of the normal turn radius).  The steering is
// vf29, called by amun_Torpedo::Update each sub-step; it only changes the gyro course m_fF4.
#include "Torpedo.h"
#include "SimMath.h"

static amun_LuTorpedoClass s_LuTorpedoClass;

// (inline members of Torpedo.h emitted in the Torpedo object in the original; our link emits them here)
// FUNCTION: SH3SIM 0x10020c80 amun_LuTorpedo::GetStraightRun
// FUNCTION: SH3SIM 0x10020c90 amun_LuTorpedo::SetStraightRun
// FUNCTION: SH3SIM 0x10020ca0 amun_LuTorpedo::Get128
// FUNCTION: SH3SIM 0x10020cb0 amun_LuTorpedo::Set128
// FUNCTION: SH3SIM 0x10020cc0 amun_LuTorpedo::Get12C
// FUNCTION: SH3SIM 0x10020cd0 amun_LuTorpedo::Set12C
// FUNCTION: SH3SIM 0x10020ce0 amun_LuTorpedo::Get130
// FUNCTION: SH3SIM 0x10020cf0 amun_LuTorpedo::Set130
// FUNCTION: SH3SIM 0x10020d00 amun_LuTorpedo::GetClassID
// FUNCTION: SH3SIM 0x10020d10 amun_LuTorpedo::IsKindOf
// FUNCTION: SH3SIM 0x10020d60 amun_LuTorpedo::Clone
// FUNCTION: SH3SIM 0x10020d90 amun_LuTorpedoClass::CreateInstance

// FUNCTION: SH3SIM 0x10022ec0
amun_LuTorpedoClass::amun_LuTorpedoClass()
{
    ExportClass("amun_LuTorpedo", "LuTorpedo Controller.", (RuntimeCategory)1001,
        new CCopyProp("straight_run", "float", "Torpedo's straight run distance [m].", (void *)offsetof(amun_LuTorpedo, m_fStraightRun), 4, 0));
}
ENG_ASSERT_OFFSET(amun_LuTorpedo, m_fStraightRun, 0x124);

// FUNCTION: SH3SIM 0x10022f30 ??0amun_LuTorpedo@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
amun_LuTorpedo::amun_LuTorpedo(sRuntimeInstance **list, sObject *owner) : amun_Torpedo(list, owner)
{
    m_f128 = 0;
    m_n134 = 0;
    m_f138 = 0;
    m_nType = 7;
    m_fStraightRun = 2500.0f;
    m_f120 = 105.0f;
    m_f12C = 800.0f;
    m_f130 = 90.0f;
}

// FUNCTION: SH3SIM 0x10022f90 ??_Gamun_LuTorpedo@@UAEPAXI@Z

// FUNCTION: SH3SIM 0x10022fc0 ??0amun_LuTorpedo@@QAE@AAV0@@Z
amun_LuTorpedo::amun_LuTorpedo(amun_LuTorpedo &other) : amun_Torpedo(other)
{
    m_fStraightRun = other.m_fStraightRun;
    m_f120 = other.m_f120;
    m_f128 = other.m_f128;
    m_f12C = other.m_f12C;
    m_f130 = other.m_f130;
    m_n134 = other.m_n134;
    m_f138 = 0;
}

// FUNCTION: SH3SIM 0x10023030
sRuntimeClass *amun_LuTorpedo::GetRuntimeClass()
{
    return &s_LuTorpedoClass;
}

// The angular distance of two angles in [0, pi] (Turret.cpp has the same inline).   // FITTED
inline float SimAngDist(float d)
{
    if (d < 0)
        d = -d;
    if (d <= 3.1415925f)
        return d;
    return 6.2831850f - d;
}

// Converts the pattern settings to scene units/radians and makes the base course absolute; the
// sign of the leg angle is chosen so that the first turn goes the shorter way from the gyro course.
// FUNCTION: SH3SIM 0x10023040
int amun_LuTorpedo::Init()
{
    int r = amun_Torpedo::Init();
    if (r)
        return r;
    m_fStraightRun = m_fStraightRun != 0 ? m_fStraightRun * 0.1f : m_vFC[1] + m_vFC[1];
    m_f120 *= 0.1f;
    m_f138 = 0;
    m_f12C *= 0.1f;
    float w = m_f130 * 0.017453292f;
    m_f130 = w;
    float a = (m_f128 = m_f108 - m_f128 * 0.017453292f) - m_fF4;
    SimWrap(&a, -3.1415925f, 3.1415925f);
    float b = a + m_fF4;
    m_f128 = b;
    if (SimAngDist(b - w - m_fF4) > SimAngDist(b + w - m_fF4))
        m_f130 = -w;
    return 0;
}

// The pattern state machine (m_n134): 0 straight run -> first turn (pattern turn rate from now
// on); 1/2 turning until the heading reaches the gyro course, then 3 = on a leg (the first leg
// counts half its length, so the pattern is centred on the base course); at the end of a leg the
// course flips to the other side of the base course.
// FUNCTION: SH3SIM 0x100231a0
void amun_LuTorpedo::vf29(float)
{
    switch (m_n134) {
    case 0:
        if (m_vFC[2] > m_fStraightRun) {
            m_n134 = 1;
            m_fF4 = m_f128 - m_f130;
            m_f110 = m_vFC[0] / m_f120;
            m_f130 = -m_f130;
        }
        break;
    case 1:
    case 2:
        if (m_f108 == m_fF4) {
            m_f138 = m_n134 == 1 ? m_vFC[2] - m_f12C * 0.5f : m_vFC[2];
            m_n134 = 3;
        }
        break;
    case 3:
        if (m_vFC[2] - m_f138 >= m_f12C) {
            m_n134 = 2;
            m_fF4 = m_f128 - m_f130;
            m_f130 = -m_f130;
        }
        break;
    }
}
