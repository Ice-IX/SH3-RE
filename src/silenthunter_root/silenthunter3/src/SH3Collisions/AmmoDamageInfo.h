// AmmoDamageInfo.h - the ammunition damage user data (SH3Collisions.act; no __FILE__ strings, the
// header name is a reconstruction).  The class names are attested by the export
// ?rtClass@?$TRuntime@VCExplossive@@$0FKKPCBMD@VsAmmoDamageInfo@@VsRuntimeAmmoDamageInfo@@@@...
#ifndef SH3COLLISIONS_AMMODAMAGEINFO_H
#define SH3COLLISIONS_AMMODAMAGEINFO_H
#include "../Kernel/Kernel.h"
#include "../property/property.h"

#define AMMODAMAGEINFO_CLASSID 0x368B14FE

// The armor of a hit object (another TU, 0x100018f0).
struct CArmorInfo
{
    float GetArmor(int zone, int part);
};

// An object hit by an ammunition (another TU's class; only the members used here).
struct CHitTarget
{
    char        _pad[0x40];
    int         m_nID;              // +0x40
    char        _pad44[0x50 - 0x44];
    char       *m_pZone;            // +0x50  (+0x10: its zone index)
    int         m_nPart;            // +0x54
    char        _pad58[0x5C - 0x58];
    CArmorInfo *m_pArmor;           // +0x5C  (+0xB0: its default armor)
};

// Switches the user data's runtime class on and off (second base of the runtime class).
#ifndef SH3COL_IRUNTIMESWITCH
#define SH3COL_IRUNTIMESWITCH
struct IRuntimeSwitch
{
    virtual void Enable(bool enable) = 0;
};
#endif

// The "AmmoDamageInfo" user data attached to a shell, torpedo, depth charge or other ammunition
// object: how many hit points it takes off (EF, the "effective force"), which armor it
// penetrates (AP) and its splash radii.  Explossive (CExplossive) derives from it.
class sAmmoDamageInfo : public sRuntimeInstance
{
public:
    float m_fMinEF;                 // +0x18  "MinEF" (10)
    float m_fMaxEF;                 // +0x1C  "MaxEF" (20)
    float m_fAP;                    // +0x20  "AP" (25)
    float m_fMinRadius;             // +0x24  "MinRadius" (in tenths)
    float m_fMaxRadius;             // +0x28  "MaxRadius" (in tenths)
    float m_fEF;                    // +0x2C  rolled by Randomize
    float m_fFactor;                // +0x30  1 +- s_fVariation
    int   m_n34;                    // +0x34

    sAmmoDamageInfo(sRuntimeInstance **list, sObject *owner = 0);
    sAmmoDamageInfo(sAmmoDamageInfo &other);
    virtual ~sAmmoDamageInfo();
    virtual unsigned int GetClassID() { return AMMODAMAGEINFO_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == AMMODAMAGEINFO_CLASSID || sRuntimeInstance::IsKindOf(classID); }
    virtual sRuntimeInstance *Clone();
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Load(char *data, int size);
    virtual char *GetData(int what, int *size);
    virtual float GetDamage(float distance, float armor, int mode);
    virtual void Randomize();
    virtual int Penetrates(int id, CHitTarget *hit);


    static bool  s_bEnabled;        // the runtime class is visible (sRuntimeAmmoDamageInfo::Enable)
    static float s_fVariation;      // relative random spread of AP per shot (0.2 = +-20%)
    static float s_fArmorFactor;    // EF needed per armor point (4)
};

class sRuntimeAmmoDamageInfo : public CRuntimeProps, public IRuntimeSwitch
{
public:
    sRuntimeAmmoDamageInfo();
    virtual unsigned int GetClassID() { return AMMODAMAGEINFO_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new sAmmoDamageInfo(list, (sObject *)id0);
    }
    virtual void Enable(bool enable); virtual int Message(int msg, unsigned int p1, unsigned int p2);
};

#ifdef SH3COLLISIONS_CP
// hsie.collision_damage (CPCollisions.cpp, docs/community-patches/N4.md): the factor (0 = off), the ammo whose
// GetDamage scales (HitDamage's hull call on the player's boat), and the arming helper.
extern const float *g_cpColFactor;
extern void *g_cpColScaled;
void CPCol_HullBegin(void *source, void *col, void *ammo);
// ColisionableObject::HitDamage's hull block: only OnCollision passes `zones` with type 3, and only with the
// factor on (CPCOL_SOURCE in SH3CollisionEffects.cpp)
#define CPCOL_HULL_BEGIN(zones, type, ammo) \
    if ((zones) && (type) == 3 && g_cpColFactor) CPCol_HullBegin((zones), this, (ammo));
#define CPCOL_HULL_END(zones, type) \
    if ((zones) && (type) == 3 && g_cpColFactor) g_cpColScaled = 0;
#else
#define CPCOL_HULL_BEGIN(zones, type, ammo)
#define CPCOL_HULL_END(zones, type)
#endif

#endif
