// GunCrewHelpers.h -- the gun crews' inline helpers shared by MisFight.cpp, CrewAI.cpp and ContactSettings.cpp,
// included where the first of them (CrewUnit) stood: each file's callers follow it.  Needs MisFight_views.h,
// Kernel (Random32), the contact list and selection (g_pContactList, Selection_Set), g_pRadioReports and
// CCrewAIConfig first.
#ifndef MISSION_GUNCREWHELPERS_H
#define MISSION_GUNCREWHELPERS_H

inline unit_Ship* CrewUnit(CCrewAI* ai) { return (unit_Ship*)((void**)ai->m_pHandler)[0x84 / 4]; }
__forceinline void StopGun(SGunCtl* g)
{
    float* aim = g->m_aim;
    aim[5] = 0;
    aim[4] = 0;
    aim[3] = 0;
    aim[2] = 0;
    aim[1] = 0;
    aim[0] = 0;
    float* lead = g->m_lead;
    lead[2] = 0;
    lead[1] = 0;
    lead[0] = 0;
    if (!(g->m_nFlags & 2)) {
        g->SetBearing(g->m_fRestBearing);
        g->SetElevation(g->m_fRestElevation);
        g->m_n19c = 0;
    }
}
// Uniform random value in [lo, hi] (hi if the range is empty).
__forceinline float RandomBetween(float lo, float hi)
{
    if (lo >= hi)                   // operand order as RandomFloat 0x417ee0 (same test)
        return hi;
    double r = Random32() * 2.3283064365386963e-10;
    return (float)(r * (hi - lo) + lo);
}
float __cdecl BearingTo(CEarthCoords* from, float heading, CEarthCoords* to);   // 0x490a10
__forceinline bool AnyGunCanAim(SGunNode* n, int type, float bearing)
{
    for (; n; n = n->m_pNext) {
        SGunCtl* g = n->m_pGun;
        if (g->m_nType == type && g->CanAim(bearing, 0.17453292f))
            return true;
    }
    return false;
}
bool __cdecl IsSeaUnitClass(int cls);                       // 0x490920: warship, submarine or merchant
float RelativeBearing(CEarthCoords* from, float heading, CEarthCoords* to);   // 0x4b6f10 (MisEvTrigObj.cpp)
// The deck gun crew picks the enemy ship that the gun can bear on, closest to beam-on.
// FITTED helper (tenth sweep): SelectTargetInSights' body after the player test, with the owner as a parameter (see 0x4c2ab0 below)
static __forceinline void SelectInSights(CGunCrewTask* t, CCrewAI* own, unit_Ship* unit)
{
    sUnitContact* best = 0;
    float bestAngle = 3.4028235e38f;
    CEarthCoords pos(own->m_pos);   // copied from a parameter's member: cl knows it cannot alias pos, so one vptr store after the loads (sh3.exe 0x4c2aea..0x4c2b27)
    GetUnitHeading((SUnitSim*)unit);
    sUnitContact* c = g_pContactList;
    if (c) {
        for (; c; c = (sUnitContact*)c->next) {
            if (c->m_bRemoved || (c->m_kind != 1 && c->m_kind != 2) || !(c->m_flags & 1))
                continue;
            CCrewAI* ai = t->m_pOwner; if (c->m_side != ai->m_n124 || !c->m_nSamples || !IsSeaUnitClass(c->m_type))
                continue;
            if ((float)pos.DistanceTo(c->m_samples[0].m_pos) >= CCrewAIConfig::ms_deckGunsRange)   // FITTED cast: sh3.exe 0x4c2bc6 fcomp [range] on the call result
                continue;
            unit_Ship* u = CrewUnit(ai);
            if (!u)
                continue;
            float b = BearingTo((CEarthCoords*)u->m_p, GetUnitHeading((SUnitSim*)u), &c->m_samples[0].m_pos);
            b *= 0.017453292f;
            if (AnyGunCanAim((SGunNode*)u->m_2B8.m_pGuns, 0, b)) {
                float off = (float)fabs(90.0f - (float)fabs(RelativeBearing(&c->m_samples[0].m_pos, c->m_samples[0].m_fHeading, &pos)));
                if (off < bestAngle) {
                    bestAngle = off;
                    best = c;
                }
            }
        }
        if (best) {
            Selection_Set(best, 3, 0);
            g_pRadioReports->PlayCrewSound(1);
            return;
        }
    }
    g_pRadioReports->PlayCrewSound(3);
}
inline sRefTarget* ContactTarget(sUnitContact* c)
{
    sRefTarget* t = 0;
    CTypeID* r = c->m_pUnit;
    if (r && r->m_lTypeID)
        t = ((SContactUnitObj*)r->m_lTypeID)->m_pTarget;
    return t;
}
inline float FastSqrt(float x)
{
    int i = (*(unsigned int*)&x >> 1) + 0x1fbc4b00;   // unsigned shift: sh3.exe 0x4c3ad4 shr eax,1
    return *(float*)&i;
}

#endif
