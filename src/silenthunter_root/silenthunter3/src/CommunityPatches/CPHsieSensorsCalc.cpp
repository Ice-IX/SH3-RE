// CPHsieSensorsCalc.cpp -- the pure computations of WP5's H.sie V16B1 features (declared in CPHsieSensors.h,
// namespace cp::hsie).  No game data: src/tests/CommunityPatches/test_cp_hsie_sensors.cpp links this TU
// (with CPHsieCoreCalc.cpp) alone.
//
// Credit: H.sie (V16B1 hardcode fixes).  Re-implemented from the documented logic (docs/community-patches/
// INVENTORY.md "H.sie A" and "H.sie C"; the caves' addresses are given per function); no patch code is
// copied.  Only CRT functions sh3.exe already imports are used (pow compiles to the imported _CIpow).
#ifdef CP_ENABLED
#include <math.h>
#include <string.h>
#include "CPHsieCore.h"
#include "CPHsieSensors.h"

namespace cp
{
namespace hsie
{

namespace
{
const float kPeriscopeDepth[4] = { 12.0f, 13.0f, 13.6f, 16.0f };    // .pconst 0x63c004
const float kHydrophoneDepth[4] = { 7.7f, 9.0f, 9.5f, 8.5f };      // .pconst 0x63c014
const float kSnorkelCap[3] = { 0.45f, 0.25f, 0.0f };                // .pconst 0x63c024

unsigned Bits(float f)
{
    unsigned u;
    memcpy(&u, &f, sizeof(u));
    return u;
}
}

int ClassIndexOf(int boatClass)
{
    // the patch indexes its tables with g_CampaignMode unchecked; a value outside 0..3 is clamped here
    return boatClass < 0 ? 0 : boatClass > 3 ? 3 : boatClass;
}

float PeriscopeDepthOf(int boatClass)
{
    return kPeriscopeDepth[ClassIndexOf(boatClass)];
}

float HydrophoneDepthOf(int boatClass)
{
    return kHydrophoneDepth[ClassIndexOf(boatClass)];
}

// H.sie V16B1: hsie.wo_range_inaccuracy (cave 0x6331a2 + range_round 0x6331e7).  The cave rounds the product in st0 (1.4b 0x513c87 `fild; fmul dword`: 250 x 0.1f = 25.00000037, not 25.0f), so 25.0 .. 25.1 km gives 50 as in GWX (not the tie 0.5 -> 0)
float WatchOfficerRangeOf(float hundreds, bool inKm, bool fixKm)
{
    if (inKm && fixKm)
        return (float)(core::RangeRoundOf(hundreds * 100.0f) * 0.001);
    return (float)core::RangeRoundOf(inKm ? (double)hundreds * 0.1f : (double)hundreds * 100.0f);
}

// H.sie V16B1: hsie.radar_fix, the off path (cave 0x63326b: `fcomp table; jb keep`)
bool RadarClearMannedOf(float depth, int boatClass)
{
    return !(depth < PeriscopeDepthOf(boatClass));
}

// H.sie V16B1: hsie.hydrophone_fix (dispatcher 0x635212): reset to -1 when noisy, then count up to 10 quiet
// seconds; deaf until the 10th
void HydrophoneStepOf(float depth, int boatClass, bool diesels, float tel, int* count, int* deaf)
{
    bool noisy = !(depth > HydrophoneDepthOf(boatClass)) || (diesels && fabs(tel) > 0.01f);
    if (noisy)
        *count = -1;
    ++*count;
    if ((unsigned)*count >= 10) {
        *deaf = 0;
        *count = 10;
    } else
        *deaf = 1;
}

// H.sie V16B1: CountDamage (0x6357f5), bit compares with 0.0 and 1.0
void DieselCountOf(float e0, float e1, int* damaged, int* destroyed)
{
    *damaged = 0;
    *destroyed = 0;
    float e[2] = { e0, e1 };
    for (int i = 0; i < 2; i++) {
        unsigned b = Bits(e[i]);
        if (b == 0)
            continue;
        if (b == 0x3f800000u)
            ++*destroyed;
        else
            ++*damaged;
    }
}

// H.sie V16B1: hsie.diesel_damage, p = pow(tel, exponent[n]) * factor[n] * pdso
double DieselProbabilityOf(float tel, int damaged, const DieselParams& p)
{
    int n = damaged < 0 ? 0 : damaged > 2 ? 2 : damaged;
    return pow((double)tel, (double)p.exponent[n]) * p.factor[n] * p.pdso;
}

// H.sie V16B1: per real second = tc game seconds (0x635818 with p stored as a float)
double DieselPerRealSecondOf(double p, float tc)
{
    if (Bits(tc) == 0x3f800000u)
        return p;
    return core::AtLeastOnceOf((float)p, tc);
}

bool DieselTieOf(float e0, float e1, int destroyed)
{
    return destroyed != 1 && Bits(e0) == Bits(e1);
}

// the engine that is not destroyed; equal: the coin; otherwise the more damaged one
int DieselEngineOf(float e0, float e1, int destroyed, bool coin)
{
    if (destroyed == 1)
        return Bits(e1) == 0x3f800000u ? 0 : 1;
    if (Bits(e1) == Bits(e0))
        return coin ? 0 : 1;
    return e0 >= e1 ? 0 : 1;
}

float DieselDamageOf(float damage, float add)
{
    float s = damage + add;
    return 1.0f >= s ? s : 1.0f;
}

// H.sie V16B1: hsie.crashdive_blues (`cmp bx,1`: now 0, before 1)
bool CrashDiveEndOf(unsigned char now, unsigned char prev)
{
    return now == 0 && prev == 1;
}

// H.sie V16B1: hsie.fog_warning (fog code 3 = fog; reported while depth - 2 < the class depth)
int FogWarningOf(int fogNow, int fogPrev, float depth, int boatClass)
{
    bool now = fogNow == 3, prev = fogPrev == 3;
    if (now == prev || !(depth - 2.0f < PeriscopeDepthOf(boatClass)))
        return 0;
    return prev ? 4814 : 4818;
}

bool TCCapOf(float tc, float maxTC, float* capped)
{
    // the patch compares the float bits unsigned (equal to a float compare for TC >= 0)
    if (!(tc > maxTC))
        return false;
    *capped = maxTC;
    return true;
}

// H.sie V16B1: hsie.periscopes (`ja skip` when table > depth + 4; then |speed| >= the thresholds)
void PeriscopesOf(float depth, int boatClass, float speedKn, float blurKn, float lowerKn, bool* vibration,
                  bool* lower)
{
    *vibration = false;
    *lower = false;
    if (PeriscopeDepthOf(boatClass) > depth + 4.0f)
        return;
    float kn = (float)fabs(speedKn);
    *vibration = !(blurKn > kn);
    *lower = !(lowerKn > kn);
}

// H.sie V16B1: hsie.snorkelling (diesels while deeper than 10 m; the count keeps running)
bool SnorkelStepOf(bool diesels, float depth, unsigned* count, unsigned delaySeconds)
{
    if (!diesels || !(depth > 10.0f)) {
        *count = 0;
        return false;
    }
    ++*count;
    return *count >= delaySeconds;
}

float SnorkelCapOf(float wind, float slowWind, float stopWind)
{
    int i = (wind > slowWind ? 1 : 0) + (wind > stopWind ? 1 : 0);
    return kSnorkelCap[i];
}

// H.sie V16B1: hsie.torpedo_failure (0x6340ac): 0.98 shallower than wind/4, the date rate deeper than
// 0.4 * wind, linear between (float compares; the patch compares the bits, the same for values >= 0)
float DudProbabilityOf(float depth, float wind, int magnetic, int day, const float* impact, const float* magneticRates)
{
    const float shallow = 0.98f;
    float lo = wind * 0.25f, hi = wind * 0.4f;
    const float* t = (magnetic & 1) ? magneticRates : impact;
    float rate = t[day >= 1245 ? 2 : day >= 525 ? 1 : 0];
    if (depth < lo)
        return shallow;
    if (depth > hi)
        return rate;
    return shallow - (shallow - rate) * (depth - lo) / (hi - lo);
}

// H.sie V16B1: hsie.internal_torpedo_reload messages (low bytes of the states, as the cave compares them)
int InternalReloadMessageOf(int now, int prev)
{
    if (now == prev)
        return 0;
    unsigned char c = (unsigned char)now, p = (unsigned char)prev;
    if (c == 2)
        return 4827;
    if (c == 1 && p == 2)
        return 4826;
    return 0;
}

float DiveWaitMinutesOf(int wait)
{
    return (float)wait / 60.0f + 1.0f;
}

// H.sie V16B1: hsie.external_torpedo_reload state machine (0x63541b)
ExtReloadOut ExtReloadStepOf(int* state, int event, int* diveRequest, int* wait, float tc, unsigned (*rng)())
{
    ExtReloadOut o;
    o.cap = false;
    o.msg = 0;
    o.value = 0.0f;
    switch (*state) {
    case 0:
        if (event == 3) {
            *state = 3;
            o.msg = 4821;
        } else if (event == 1) {
            *state = 1;
            o.msg = 4819;
        }
        break;
    case 3:
        if (event == 0)
            *state = 0;
        else if (event == 1) {
            *state = 1;
            o.msg = 4819;
        }
        break;
    default:                                // 1, 2 (and any other value)
        o.cap = true;
        if (*state == 1) {
            if (event == 0) {
                *state = 0;
                o.msg = 4820;
            } else if (*diveRequest == 1) {
                *diveRequest = 0;
                *state = 2;
                *wait = (int)(rng() & 0x1ff) + 270;
                o.msg = 4822;
                o.value = DiveWaitMinutesOf(*wait);
            } else if (event == 3) {
                *state = 3;
                o.msg = 4821;
            }
        } else {
            *wait = core::RoundNearestEven((double)((float)*wait - tc));   // fild / fsubp / fistp
            if (*wait <= 0) {
                *state = 0;
                *wait = 0;
                o.msg = 4824;
            }
        }
    }
    return o;
}

// H.sie V16B1: the dive command lockout (0x633492): Set_depth 0xa2, Dive 0xa4, Periscope_depth 0xa6,
// Snorkel_depth 0xa7, Crash_dive 0xad (low byte of the command word) while S is 1 or 2
bool DiveLockoutOf(int state, int cmd, int* diveRequest, bool* report)
{
    *report = false;
    if ((unsigned)(state - 1) > 1u)
        return false;
    int c = cmd & 0xff;
    if (c != 0xa4 && c != 0xa6 && c != 0xa7 && c != 0xa2 && c != 0xad)
        return false;
    if (c == 0xad && state == 1)
        *diveRequest = 1;
    *report = state == 2;
    return true;
}

// H.sie V16B1: hsie.pistol_switch_all_tubes (0x633fcc): tubes 0..5 of the selection mask
void PistolAllSelectedTubesOf(void* tdc, int v)
{
    if (!tdc)
        return;
    char* ts = *(char**)((char*)tdc + 0x2c);            // CTDC::m_pTubes (wpn_SubTorpedoSys*)
    unsigned mask = *(unsigned*)((char*)tdc + 0x30);    // CTDC::m_nSelected
    if (!ts)
        return;
    char* tubes = *(char**)(ts + 0xac);                 // wpn_SubTorpedoSys::m_pTubes (STorpTube[], 0x38 bytes)
    int n = *(int*)(ts + 0xb0);                         // m_nTubes (the patch assumes 6)
    for (int t = 0; t <= 5 && t < n; t++) {
        if (!(mask & (1u << t)) || !tubes)
            continue;
        char* torp = *(char**)(tubes + t * 0x38);       // STorpTube::m_pTorpedo
        if (!torp)
            continue;
        char* wire = *(char**)(torp + 0xe8);            // amun_Torpedo::m_pSteer (the pistol)
        if (wire)
            *(bool*)(wire + 0x24) = v == 1;             // impact 0 / magnetic 1
    }
}

} // namespace hsie
} // namespace cp
#endif
