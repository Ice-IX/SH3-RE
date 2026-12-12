// AmmoDamageInfo.cpp - the "AmmoDamageInfo" user data (SH3Collisions.act, 0x10001000-0x10001663;
// the image has no __FILE__ strings, so the file name is a reconstruction).  The damage an
// ammunition does: a random effective force between MinEF and MaxEF, falling off between
// MinRadius and MaxRadius (stored in tenths), against an armor level (AP).
#include "AmmoDamageInfo.h"
#include "ColisionableObject.h"   // SRayHit, ColisionableObject::GetArmor
#include "SH3ZonesCtrl.h"        // CZoneState

bool  sAmmoDamageInfo::s_bEnabled = true;
float sAmmoDamageInfo::s_fVariation = 0.2f;
float sAmmoDamageInfo::s_fArmorFactor = 4.0f;

// FUNCTION: SH3COLLISIONS 0x10001530
sAmmoDamageInfo::sAmmoDamageInfo(sRuntimeInstance **list, sObject *owner) : sRuntimeInstance(list)
{
    m_fMinEF = 10.0f;
    m_fMaxEF = 20.0f;
    m_fAP = 25.0f;
    m_n34 = 0;
    m_fMaxRadius = 0;
    m_fMinRadius = 0;
    Randomize();
}

// FUNCTION: SH3COLLISIONS 0x10001000
void sRuntimeAmmoDamageInfo::Enable(bool enable) { sAmmoDamageInfo::s_bEnabled = enable; }

// FUNCTION: SH3COLLISIONS 0x10001010
sAmmoDamageInfo::~sAmmoDamageInfo() {}

sRuntimeAmmoDamageInfo g_sRuntimeAmmoDamageInfo;

// FUNCTION: SH3COLLISIONS 0x10001050
sRuntimeClass *sAmmoDamageInfo::GetRuntimeClass() { return s_bEnabled ? &g_sRuntimeAmmoDamageInfo : 0; }

// Armor penetration test for a hit on object `id`: 0 = the hit is not on this object, 2 = the
// randomized AP (m_fFactor * AP) reaches the armor of the hit zone (or the object's default
// armor when no zone was hit), 1 = it does not penetrate.
// FUNCTION: SH3COLLISIONS 0x10001060
int sAmmoDamageInfo::Penetrates(sObject *obj, SRayHit *hit)
{
    if (obj != hit->m_pHit)
        return 0;
    float armor;
    if (hit->m_pZone)
        armor = hit->m_pColObj->GetArmor(hit->m_pZone->m_pZone, hit->m_pZoneType);
    else
        armor = hit->m_pColObj->m_fArmor;
    return m_fFactor * m_fAP >= armor ? 2 : 1;
}

// The radii are stored in the data file as ten times their in-game value: Load scales them
// down, GetData (used when the data is written back) scales them up around the base call.
// FUNCTION: SH3COLLISIONS 0x100010c0
int sAmmoDamageInfo::Load(char *data, int size)
{
    int r = sRuntimeInstance::Load(data, size);
    m_fMinRadius *= 0.1f;
    m_fMaxRadius *= 0.1f;
    return r;
}

// FUNCTION: SH3COLLISIONS 0x10001100
char *sAmmoDamageInfo::GetData(int what, int *size)
{
    m_fMinRadius *= 10.0f;
    m_fMaxRadius *= 10.0f;
    char *r = sRuntimeInstance::GetData(what, size);
    m_fMinRadius *= 0.1f;
    m_fMaxRadius *= 0.1f;
    return r;
}

// Uniform random float in [min, max) from the engine's 32-bit generator (scaled by 2^-32);
// returns max when the range is empty.
// FUNCTION: SH3COLLISIONS 0x10001160
float RandomRange(float min, float max)
{
    if (min >= max)
        return max;
    return (float)((max - min) * (Random32() * 2.3283064365386963e-10) + min);
}

// The runtime class: registers "AmmoDamageInfo" (category 1002 = user data) and its editable
// properties with their byte offsets into sAmmoDamageInfo.
// FUNCTION: SH3COLLISIONS 0x100011b0
sRuntimeAmmoDamageInfo::sRuntimeAmmoDamageInfo()
{
    ExportClass("AmmoDamageInfo", "AmmoDamageInfo User Data.", (RuntimeCategory)1002,
        new CCopyProp("MinEF", "float", "The min hit points this ammunition worths", (void *)offsetof(sAmmoDamageInfo, m_fMinEF), 4,
        new CCopyProp("MaxEF", "float", "The max hit points this ammunition worths", (void *)offsetof(sAmmoDamageInfo, m_fMaxEF), 4,
        new CCopyProp("AP", "float?=10", "The armor level it penetrates", (void *)offsetof(sAmmoDamageInfo, m_fAP), 4,
        new CCopyProp("MinRadius", "float?=0", "The minimum radius of splash damage. The ammunition takes all its hitpoints util this distance", (void *)offsetof(sAmmoDamageInfo, m_fMinRadius), 4,
        new CCopyProp("MaxRadius", "float?=0", "The maximum radius of splash damage. The ammunition takes no hitpoints beyond this distance. If 0 no splash", (void *)offsetof(sAmmoDamageInfo, m_fMaxRadius), 4, 0))))));
}
ENG_ASSERT_OFFSET(sAmmoDamageInfo, m_fMinEF, 0x18);
ENG_ASSERT_OFFSET(sAmmoDamageInfo, m_fMaxEF, 0x1c);
ENG_ASSERT_OFFSET(sAmmoDamageInfo, m_fAP, 0x20);
ENG_ASSERT_OFFSET(sAmmoDamageInfo, m_fMinRadius, 0x24);
ENG_ASSERT_OFFSET(sAmmoDamageInfo, m_fMaxRadius, 0x28);

// Rolls the per-shot values: the effective force EF in [MinEF, MaxEF] and the AP factor
// 1 +- s_fVariation (default +-20%).  Called on creation and on every copy (Clone).
// FUNCTION: SH3COLLISIONS 0x10001390
void sAmmoDamageInfo::Randomize()
{
    m_fEF = RandomRange(m_fMinEF, m_fMaxEF);
    m_fFactor = RandomRange(-s_fVariation, s_fVariation) + 1.0f;
}

// The damage (hit points) this shot does at `distance` from the impact against `armor`.
// Splash fall-off: full EF up to MinRadius, none beyond MaxRadius, in between EF / t^2 with t
// going linearly from 1 to 4 (EF/16 at MaxRadius).  The reciprocal is the classic integer
// "magic constant" approximation plus one Newton step, as in the original.  mode 0: the damage
// counts only if EF >= s_fArmorFactor (4) * armor; mode 1: only if EF >= 4 * (armor - the
// randomized AP); other modes: no armor test.
// FUNCTION: SH3COLLISIONS 0x10001460
float sAmmoDamageInfo::GetDamage(float distance, float armor, int mode)
{
    float ef = m_fEF;
#ifdef SH3COLLISIONS_CP
    if (this == g_cpColScaled)          // community patch: collision damage factor (CPCollisions.cpp)
        ef *= *g_cpColFactor;
#endif
    if (distance > 0.0f) {
        if (distance > m_fMaxRadius)
            return 0.0f;
        if (distance > m_fMinRadius) {
            float t = (distance - m_fMinRadius) * 3.0f / (m_fMaxRadius - m_fMinRadius) + 1.0f;
            float x = t * t;
            int i = 0x7EF0D000 - *(int *)&x;
            float y = *(float *)&i;
            ef *= (2.0f - y * x) * y;
        }
    }
    switch (mode) {
    case 0:
        return ef >= s_fArmorFactor * armor ? ef : 0.0f;
    case 1:
        return ef >= (armor - m_fFactor * m_fAP) * s_fArmorFactor ? ef : 0.0f;
    }
    return ef;
}

// FUNCTION: SH3COLLISIONS 0x10001580
sAmmoDamageInfo::sAmmoDamageInfo(sAmmoDamageInfo &other) : sRuntimeInstance(other)
{
    m_fMinEF = other.m_fMinEF;
    m_fMaxEF = other.m_fMaxEF;
    m_fAP = other.m_fAP;
    m_n34 = other.m_n34;
    m_fMinRadius = other.m_fMinRadius;
    m_fMaxRadius = other.m_fMaxRadius;
    Randomize();
}

// FUNCTION: SH3COLLISIONS 0x100015d0
sRuntimeInstance *sAmmoDamageInfo::Clone() { return new sAmmoDamageInfo(*this); }

// In-class members emitted with the vftables (bound by sh3match):
// FUNCTION: SH3COLLISIONS 0x10001020
// sAmmoDamageInfo::IsKindOf
// FUNCTION: SH3COLLISIONS 0x10001150
// operator delete (EngOperators.h)
// FUNCTION: SH3COLLISIONS 0x10001330
// sRuntimeAmmoDamageInfo::GetClassID
// FUNCTION: SH3COLLISIONS 0x10001340
// ??_GCCopyProp
// FUNCTION: SH3COLLISIONS 0x10001360
// ??_GAmmoDamageInfo
// FUNCTION: SH3COLLISIONS 0x10001600
// sRuntimeAmmoDamageInfo::CreateInstance

// The runtime class answers MSG_GET_SWITCH (0x2711) with its IRuntimeSwitch, as CSinkingEffectsClass::Message
// does (the original's vftable slot 3 is that function, ICF-folded at 0x10012eb0; callcheck 2026-11-24:
// ours had no override and fell back to sVirtual::Message).
int sRuntimeAmmoDamageInfo::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == 0x2711)
        return (int)(IRuntimeSwitch *)this;
    return 0;
}
