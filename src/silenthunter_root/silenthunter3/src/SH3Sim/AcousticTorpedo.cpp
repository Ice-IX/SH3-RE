// AcousticTorpedo.cpp - amun_AcousticTorpedo, the acoustic homing torpedo (our file name; the
// runtime class name "amun_AcousticTorpedo", its description and the property name are attested).
// TU 28 of the map in re/docs/sh3sim.md: 0x10023580-0x100236af (the region after it,
// 0x100236b0-0x1002576f, holds the ammunition and AI net classes' members and the stream helpers;
// not written).  The class is declared in Torpedo.h.  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: the acoustic homing torpedo (T_V).  The straight (unguided)
// run is at least 400 m; after it the steering slot vf29 (0x100236b0) listens every 2 s for the
// loudest ship: m_f124 (default 700 m) becomes (3 / m_f124)^2, the distance attenuation, and
// m_f12C / m_f128 (0.2 / 0.1) are the source's / the torpedo's directivity (0: all round, 1:
// only ahead).
#include "Torpedo.h"
#include "Hydro.h"
#include <math.h>

inline float SimSqr(float x) { return x * x; }   // FITTED

// The engine's fast 1/sqrt with one Newton step (out of line in the original, in Airplane's
// range; its only caller is vf29 below).   // our name
// FUNCTION: SH3SIM 0x10004330
__declspec(noinline) float SimRsqrt(float x)
{
    int i = 0x5f3485bd - (*(int *)&x >> 1);
    float y = *(float *)&i;
    return y * (1.5f - y * y * x * 0.5f);
}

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
        new CCopyProp("straight_run", "float", "Torpedo's straight run distance [m].", (void *)offsetof(amun_AcousticTorpedo, m_fStraightRun), 4, 0));
}
ENG_ASSERT_OFFSET(amun_AcousticTorpedo, m_fStraightRun, 0x120);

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

// The homing, every 2 s once the straight run is done: of the ships (class SHIP_CLASSID) with
// position height minus "gc_height" (+0x180) at or below 0, the loudest heard
// signal wins: the noise (|thrust| / (drag coefficient x 67.4)) at the propellers (0.2 hull
// lengths behind the centre), attenuated by distance (1 / (1 + d^2 m_f124)) and weighted by the
// source's directivity (m_f12C, against the ship's heading) and the torpedo's (m_f128, against its
// own heading); a signal must reach 0.1.  The gyro course m_fF4 becomes the current heading turned
// by -pi, 0 or +pi by the side the winner is on (as the original: a half turn, not a lead angle).
// FUNCTION: SH3SIM 0x100236b0
void amun_AcousticTorpedo::vf29(float dt)
{
    if (m_vFC[2] > m_fStraightRun) {
        m_f130 -= dt;
        if (m_f130 <= 0) {
            m_f130 = 2.0f;
            float best = 0.1f;
            float side = 0;
            for (SSimAutoList *e = (SSimAutoList *)s_p44980; e; e = (SSimAutoList *)e->next) {
                unit_Ship *u = (unit_Ship *)e->m_nC;
                if (!u->IsKindOf(SHIP_CLASSID))
                    continue;
                if (u->m_Frame.t[1] - u->m_f180 > 0)
                    continue;
                float noise = (float)fabs(*(float *)&u->m_n328) / (*(float *)&u->m_300.m_n1C * 67.400467f);
                if (noise < best)
                    continue;
                float k = *(float *)&u->m_n188 * 0.2f;
                Transform3D &T = ((sObject *)target)->local;
                float d[3];     // the propellers' point, then the direction to it
                float p0 = u->m_Frame.t[0] - k * u->m_Frame.r.m[0][2];
                d[1] = u->m_Frame.t[1] - k * u->m_Frame.r.m[1][2];
                d[2] = u->m_Frame.t[2] - k * u->m_Frame.r.m[2][2];
                *(volatile float *)&d[0] = p0 - T.t[0] * 10.0f;
                d[1] -= T.t[1] * 10.0f;
                d[2] -= T.t[2] * 10.0f;
                float d2 = *(volatile float *)&d[0] * *(volatile float *)&d[0] + (d[1] * d[1] + d[2] * d[2]);
                float s = noise / (d2 * m_f124 + 1.0f);
                if (s < best)
                    continue;
                // (volatile here and on d[0]: the float stores the original makes around its
                // standard-convention call of SimRsqrt; our link knows the callee and would keep s and
                // d[0] on the x87 stack, unrounded.  d[1] (the propellers' height) stays unrounded in
                // ours, rounded in the original: a 53-bit-only difference, docs/dll-rebuild/P9.md)
                volatile float sv = s;
                float r = SimRsqrt(d2);
                d[0] *= r;
                d[2] *= r;
                float v = ((d[0] * u->m_Frame.r.m[0][2] + d[2] * u->m_Frame.r.m[2][2]) * (1.0f - m_f12C) + (m_f12C + 1.0f))
                          * sv * 0.5f;
                if (v < best)
                    continue;
                v = v * ((d[2] * T.m[2][2] + d[0] * T.m[0][2]) * (1.0f - m_f128) + (m_f128 + 1.0f)) * 0.5f;
                if (v < best)
                    continue;
                best = v;
                side = d[2] * T.m[2][0] + d[0] * T.m[0][0];
            }
            m_fF4 = m_f108 - (side < 0 ? -1.0f : side > 0 ? 1.0f : 0.0f) * 3.1415925f;
        }
    }
}
