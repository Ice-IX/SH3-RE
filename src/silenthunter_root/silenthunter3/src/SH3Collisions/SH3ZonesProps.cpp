// SH3ZonesProps.cpp - the "SH3ZonesProps" user data (SH3Collisions.act, 0x10010730-0x10011e8f; the
// image has no __FILE__ strings, so the file name is a reconstruction; the class name is attested
// by its runtime class).  The global zone properties of Data\Zones.cfg: the zone types (category,
// multiplier, flotability, flooding time, hit points, armour, the explosion effects of their
// cargo), the 14 compartment names of the submarine interior and the global damage factors.  One
// CZonesProps object is shared by every SH3ZonesProps instance (g_pZonesProps).
#include <string.h>
#include <stdio.h>
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/Utils.h"
#include "../FileManager/FileManager.h"
#include <vector>
#include <stdlib.h>
#include "AmmoDamageInfo.h"
#include "../Stability/Stability.h"
STAB_SWITCH(FixZonesForceMultiplier, 0)     // A3-COL-02 (category B): honour Zones.cfg's <cargo>ForceMultiplyer
STAB_SWITCH(IniParserFix, 1)               // INI-PARSER (GAMEPLAY_FIXES.md): the Category / CargoType names without
// leading / trailing spaces and tabs ("Category=Engines Room   " finds "Engines Room", Stability.h StabTrimBlanks /
// StabTrimCopy); the value in the ini stays as it is.  Off (or without STAB_ENABLED): the name unchanged.
#ifdef STAB_ENABLED
#define ZONES_INI_NAME(s)               (STAB_FIX(IniParserFix) ? StabTrimBlanks(s) : (s))
#define ZONES_INI_NAME_COPY(s, buf)     (STAB_FIX(IniParserFix) ? StabTrimCopy(s, buf, sizeof(buf)) : (s))
#else
#define ZONES_INI_NAME(s)               (s)
#define ZONES_INI_NAME_COPY(s, buf)     (s)
#endif
//
#define ZONESPROPS_CLASSID  0x346F3CD1
#define MSG_ZP_GETPROPS     7000            // FITTED names
#define MSG_ZP_SAVE         7001
#define MSG_ZP_COUNT        7002
#define MSG_ZP_GETTYPE      7003
#define MSG_ZP_GETSWEEP     0x249855BF

struct CZoneState;
typedef int (*ZoneFn)(sObject *obj, CZoneState *zone, void *ctx);
sObject *SweepZones(sObject *obj, ZoneFn fn, void *ctx);      // SH3ZonesCtrl.cpp

// A cargo type: the explosion of a zone filled with it is multiplied by m_fFactor.  // FITTED names
struct SCargoType
{
    int   m_nID;
    char  m_szName[12];
    sObject *m_pExplosion;          // +0x10  "<name>Explosion" of Global Params
    float m_fFactor;                // +0x14  "<name>ForceMultiplyer"
};

static SCargoType s_CargoTypes[4] = {
    { 0, "None", 0, 0.0f }, { 1, "Ammo", 0, 2.0f }, { 2, "Fuel", 0, 1.0f }, { 3, "Custom", 0, 1.0f },
};

// The compartments of the submarine interior (ShipDamageState's HasFloodIn/HasDamageOn).
static char *s_szCompartments[14] = {
    "Engines Room", "Propulsion", "Keel", "Fuel Bunkers", "Fore Ammo Bunker", "Aft Ammo Bunker",
    "Command Room", "Batteries", "Compressor", "Command Deck", "Heavy Weapons", "Radio",
    "ASW Weapons", "Light Weapons",
};

// An explosion effect of a zone type ("Effect%d" = "name, chance").   // FITTED
struct SZoneEffect
{
    float    m_fLevel;              // the damage level from which the effect shows
    float    m_fScale;
    sObject *m_pEffect;
};

// A zone type of Data\Zones.cfg (0x44 bytes).   // FITTED names
class CZoneType
{
public:
    float m_fMultiplier;            // +0x04  1      "Multiplier"
    float m_fFlotability;           // +0x08  0      "Flotability"
    float m_fFloodRate;             // +0x0C  1/60   1 / "FloodingTime"
    float m_fArmor;                 // +0x10  -1     "Armor Level"
    float m_fCriticFlotation;       // +0x14  25     "Critic Flotation"
    float m_fCrashDepth;            // +0x18  -1     "Crash Depth" (in tenths)
    float m_fExplodingTime;         // +0x1C  2.5    "Exploding Time"
    bool  m_bCritical;              // +0x20         "Critical"
    float m_fCriticalChance;        // +0x24         "Critical Chance"
    bool  m_bDestructible;          // +0x28         "Destructible"
    int   m_nCategory;              // +0x2C  -1     "Category" (compartment index)
    int   m_nCargo;                 // +0x30  0      "CargoType"
    int   m_nFather;                // +0x34  -1     "Father"
    std::vector<SZoneEffect> *m_pEffects;   // +0x38  "Effect%d"
    int   m_nHitPoints;             // +0x3C  100    "HitPoints"
    float m_fDamageFactor;          // +0x40  0.01   1 / HitPoints

    CZoneType()
    {
        m_fArmor = -1.0f;
        m_fCrashDepth = -1.0f;
        m_fMultiplier = 1.0f;
        m_fFlotability = 0;
        m_fFloodRate = 1.0f / 60.0f;
        m_fCriticFlotation = 25.0f;
        m_fExplodingTime = 2.5f;
        m_bCritical = false;
        m_fCriticalChance = 0;
        m_bDestructible = false;
        m_nCategory = -1;
        m_nCargo = 0;
        m_nFather = -1;
        m_nHitPoints = 100;
        m_fDamageFactor = 0.01f;
        m_pEffects = new std::vector<SZoneEffect>;
    }
    virtual ~CZoneType() { delete m_pEffects; }
    int GetCargo(int custom);       // +0x30 is the cargo type (3: the object's own)
};

// The global zone properties (g_pZonesProps).   // FITTED names
class CZonesProps : public sRefTarget
{
public:
    char       (*m_pTypeNames)[0x40];   // +0x28
    unsigned short m_nTypes;            // +0x2C
    CZoneType   *m_pTypes;              // +0x30
    short        m_nDefault;            // +0x34  "Default" of the Zones List
    SCargoType  *m_pCargo;              // +0x38
    int          m_nCargo;              // +0x3C
    float        m_fExplosionRange;     // +0x40  "CargoExplosionRange" (in tenths)
    float        m_fCollisionFactor;    // +0x44  "Collision Factor"

    CZonesProps(int types, int def);
    __forceinline virtual ~CZonesProps()      // FITTED: __forceinline
    {
        if (m_pTypeNames)
            EngFree(m_pTypeNames);
        delete[] m_pTypes;
    }
    virtual int FindCargo(char *name);              // 11
    virtual int FindCompartment(char *name);        // 12
    virtual char *GetCompartmentName(int index);    // 13
};

CZonesProps *g_pZonesProps;                         // 0x10020680

// The zone sweep of the SH3ZonesProps instance (Message MSG_ZP_GETSWEEP).   // FITTED names
class IZonesSweep
{
public:
    virtual ~IZonesSweep() {}
    virtual sObject *Sweep(sObject *obj, ZoneFn fn, void *ctx) = 0;
};

class CZonesPropsData : public sRuntimeInstance, public IZonesSweep
{
public:
    CZonesProps *m_pProps;          // +0x1C

    CZonesPropsData(sRuntimeInstance **list, unsigned int owner);
    __forceinline CZonesPropsData(CZonesPropsData &other) : sRuntimeInstance(other)    // FITTED: __forceinline
    {
        m_pProps = g_pZonesProps;
        if (m_pProps)
            m_pProps->refcount++;
    }
    __forceinline virtual ~CZonesPropsData()  // FITTED: __forceinline
    {
        if (m_pProps) {
            int refs = m_pProps->refcount;
            m_pProps->DeleteMe();
            if (refs <= 1)
                g_pZonesProps = 0;
        }
    }
    virtual unsigned int GetClassID() { return ZONESPROPS_CLASSID; }
    virtual bool IsKindOf(unsigned int id);
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *Clone() { return new CZonesPropsData(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual sObject *Sweep(sObject *obj, ZoneFn fn, void *ctx) { return SweepZones(obj, fn, ctx); }
    void SaveConfig();
};

class CZonesPropsClass : public CRuntimeProps
{
public:
    CZonesPropsClass()
    {
        ExportClass("SH3ZonesProps", "SH3ZonesProps User Data.", (RuntimeCategory)0x3EA, 0);
    }
    virtual unsigned int GetClassID() { return ZONESPROPS_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new CZonesPropsData(list, id0);
    }
};

CZonesPropsClass g_ZonesPropsClass;


// FUNCTION: SH3COLLISIONS 0x10010730
int CZoneType::GetCargo(int custom)
{
    int cargo = m_nCargo;
    if (cargo == 3)
        cargo = custom;
    return cargo;
}

// A2-SIM-01: the zone type that stands for a zone of type -1 ("no type"). v1.3 indexed m_pTypes[-1], the
// 0x44 bytes in front of the array: new CZoneType[n] stores n there, so the last field, m_fDamageFactor, reads
// n as a float (about 1e-43: a hit adds no zone damage); the other fields are the heap block header and the
// allocation before it. In the game such zones never get here from data: CZonesCtrl::Load's Validate(&rep, true)
// removes every type -1 sphere / box (after BuildCollision, so they still collide); ~16700 stock / GWX zones are
// such collision-only zones. Only a zone kept by MSG_ZONES_SETMODE (editor) reaches these sites. The record
// reproduces the original's effect without the heap read: damage factor 0, flotability 0, not critical or
// destructible, cargo 0, no effects (the constructor's empty list). Used through STAB_ZONETYPE.
void *StabNoZoneType()
{
    static CZoneType s_none;    // A2-SIM-01
    s_none.m_fDamageFactor = 0.0f;  // (the constructor's 0.01 would make an untyped zone take damage)
    return &s_none;
}

// FUNCTION: SH3COLLISIONS 0x10010740
int CZonesProps::FindCompartment(char *name)
{
    for (int i = 0; i < 14; i++)
        if (!stricmp(name, s_szCompartments[i]))
            return i;
    return -1;
}

// FUNCTION: SH3COLLISIONS 0x10010780
char *CZonesProps::GetCompartmentName(int index)
{
    if (index >= 0 && index < 14)
        return s_szCompartments[index];
    return 0;
}

// FUNCTION: SH3COLLISIONS 0x100107b0
sRuntimeClass *CZonesPropsData::GetRuntimeClass() { return &g_ZonesPropsClass; }

// FUNCTION: SH3COLLISIONS 0x10010880
int CZonesProps::FindCargo(char *name)
{
    if (name) {
        for (int i = 0; i < m_nCargo; i++)
            if (!stricmp(name, m_pCargo[i].m_szName))
                return i;
    }
    return -1;
}

// FUNCTION: SH3COLLISIONS 0x100108e0
bool CZonesPropsData::IsKindOf(unsigned int id)
{
    return id == ZONESPROPS_CLASSID || sRuntimeInstance::IsKindOf(id);
}
const char g_szZonesCfg[] = "Data\\Zones.cfg";   // 0x1001b3b4, beside the vftables (a const array, not a pooled literal: strcat copies it by its run-time length); FITTED name
// FUNCTION: SH3COLLISIONS 0x10010b80
// Writes every zone type and the global parameters to Data\Zones.cfg.
void CZonesPropsData::SaveConfig()
{
    CIniFile ini(g_szZonesCfg, false);
    CZonesProps *zp = m_pProps;
    int name = 0;
    for (int i = 0; i < zp->m_nTypes; i++, name += 0x40) {
        CZoneType *t = &zp->m_pTypes[i];
        int cat = t->m_nCategory;
        if (cat != -1 && s_szCompartments[cat])
            ini.SetPrivateProfileString(zp->m_pTypeNames[0] + name, "Category", s_szCompartments[cat], 0);
        ini.SetPrivateProfileFloat(m_pProps->m_pTypeNames[0] + name, "Multiplier", t->m_fMultiplier, 0);
        ini.SetPrivateProfileFloat(m_pProps->m_pTypeNames[0] + name, "Flotability", t->m_fFlotability, 0);
        ini.SetPrivateProfileFloat(m_pProps->m_pTypeNames[0] + name, "FloodingTime", 1.0f / t->m_fFloodRate, 0);
        ini.SetPrivateProfileFloat(m_pProps->m_pTypeNames[0] + name, "Critic Flotation", t->m_fCriticFlotation, 0);
        ini.SetPrivateProfileFloat(m_pProps->m_pTypeNames[0] + name, "Exploding Time", t->m_fExplodingTime, 0);
        ini.SetPrivateProfileFloat(m_pProps->m_pTypeNames[0] + name, "Armor Level", t->m_fArmor, 0);
        ini.SetPrivateProfileInt(m_pProps->m_pTypeNames[0] + name, "HitPoints", t->m_nHitPoints, 0);
        float depth;
        if (t->m_fCrashDepth <= 0.0f)
            depth = t->m_fCrashDepth;
        else
            depth = t->m_fCrashDepth * 10.0f;
        ini.SetPrivateProfileFloat(m_pProps->m_pTypeNames[0] + name, "Crash Depth", depth, 0);
        ini.SetPrivateProfileYesNo(m_pProps->m_pTypeNames[0] + name, "Destructible", t->m_bDestructible, 0);
        ini.SetPrivateProfileYesNo(m_pProps->m_pTypeNames[0] + name, "Critical", t->m_bCritical, 0);
        if (t->m_bCritical && t->m_fCriticalChance != 0.0f)
            ini.SetPrivateProfileFloat(m_pProps->m_pTypeNames[0] + name, "Critical Chance", t->m_fCriticalChance, 0);
        ini.SetPrivateProfileString(m_pProps->m_pTypeNames[0] + name, "CargoType", m_pProps->m_pCargo[t->m_nCargo].m_szName, 0);
        int n = 1;
        for (unsigned int e = 0; e < t->m_pEffects->size(); e++) {
            SZoneEffect &fx = (*t->m_pEffects)[e];
            if (!fx.m_pEffect)
                continue;
            char key[32], value[64];
            sprintf(key, "Effect%d", n);
            sprintf(value, "%s, %d", fx.m_pEffect->name, (int)(fx.m_fLevel * 100.0f + 0.5f));  // P7: rounded, as the original
            ini.SetPrivateProfileString(m_pProps->m_pTypeNames[0] + name, key, value, 0);
            n++;
        }
        zp = m_pProps;
    }
    ini.SetPrivateProfileFloat("Global Params", "CargoExplosionRange", m_pProps->m_fExplosionRange * 10.0f, "The range of cargo explosion [m]");
    for (int c = 1; c < m_pProps->m_nCargo; c++) {
        char key[32];
        sprintf(key, "%sExplosion", m_pProps->m_pCargo[c].m_szName);
        sObject *fx = m_pProps->m_pCargo[c].m_pExplosion;
        ini.SetPrivateProfileString("Global Params", key, fx ? fx->name : "NONE", 0);
        sprintf(key, "%sForceMultiplyer", m_pProps->m_pCargo[c].m_szName);
        ini.SetPrivateProfileFloat("Global Params", key, m_pProps->m_pCargo[c].m_fFactor,
            "The explosion of location filled with this cargo type is multiplied by this factor");
    }
    ini.SetPrivateProfileFloat("Global Params", "Penetration Threshold", sAmmoDamageInfo::s_fVariation, 0);
    ini.SetPrivateProfileFloat("Global Params", "Armor Level Factor", sAmmoDamageInfo::s_fArmorFactor, 0);
    ini.SetPrivateProfileFloat("Global Params", "Collision Factor", m_pProps->m_fCollisionFactor, 0);
    ini.SaveFile(true);
}

// Messages from the zones editor and SH3ZonesCtrl: get the shared properties, save Zones.cfg, the
// number of zone types, the name of type p1, and the zone sweep interface.  An out-of-range p1 for
// MSG_ZP_GETTYPE falls through to MSG_ZP_GETSWEEP, as in the original.
// FUNCTION: SH3COLLISIONS 0x10010ff0
int CZonesPropsData::Message(int msg, unsigned int p1, unsigned int p2)
{
    switch (msg) {
    case MSG_ZP_SAVE:
        SaveConfig();
        break;
    case MSG_ZP_GETPROPS:
        return (int)m_pProps;
    case MSG_ZP_COUNT:
        if (m_pProps)
            return m_pProps->m_nTypes;
        break;
    case MSG_ZP_GETTYPE:
        if (!m_pProps)
            break;
        if (p1 < m_pProps->m_nTypes)
            return (int)m_pProps->m_pTypeNames[p1];
    case MSG_ZP_GETSWEEP:
        if (this)
            return (int)(IZonesSweep *)this;
        break;
    }
    return 0;
}

// FUNCTION: SH3COLLISIONS 0x100114f0
CZonesProps::CZonesProps(int types, int def) : sRefTarget(0)
{
    m_pCargo = s_CargoTypes;
    m_nCargo = 4;
    m_fExplosionRange = 1.5f;
    m_fCollisionFactor = 10.0f;
    int n = types;
    if (n < 1)
        n = 1;
    m_nTypes = (unsigned short)n;
    if (def >= types)
        def = types - 1;
    STAB_DO(if (def < 0) def = 0) m_nDefault = (short)def;   // COL-08: Default index 0..types-1
    m_pTypeNames = 0;
    m_pTypes = 0;
    if (m_nTypes) {
        m_pTypeNames = (char (*)[0x40])EngAlloc(m_nTypes << 6, 0, 0);
        m_pTypes = new CZoneType[m_nTypes];
    }
}

// FUNCTION: SH3COLLISIONS 0x100115c0
// The first instance reads Data\Zones.cfg: the zone types of the Zones List, their parameters and
// effects, the cargo explosions and the global factors.
// Layout of Data\Zones.cfg (an ini file):
//   [Zones List]   0=<type name>, 1=..., (until the first missing number), Default=<index>
//   [<type name>]  Category (a compartment name of s_szCompartments), Multiplier, Flotability,
//                  FloodingTime (seconds to flood; stored as its inverse, a rate per second),
//                  Critic Flotation, Exploding Time, Armor Level, HitPoints, Crash Depth (metres;
//                  <= 0: none), Destructible, Critical, Critical Chance, CargoType (None, Ammo, Fuel,
//                  Custom), Effect1..Effect99 ("<effect object>, <damage percent>"), Father (type
//                  index of the parent zone type)
//   [Global Params] CargoExplosionRange (metres), <cargo>Explosion (effect object, default
//                  #Splinter_explosion), <cargo>ForceMultiplyer (written by SaveConfig, read only
//                  with FixZonesForceMultiplier: A3-COL-02), Penetration Threshold (the AP
//                  variation of AmmoDamageInfo), Armor Level Factor, Collision Factor
// Distances in metres are divided by 10 on load (the collision code's units) and multiplied
// back on save.  Effect objects are looked up in the scene root's object library (+0xB4).
CZonesPropsData::CZonesPropsData(sRuntimeInstance **list, unsigned int owner) : sRuntimeInstance(list)
{
    m_pProps = 0;
    if (g_pZonesProps) {
        m_pProps = g_pZonesProps;
        m_pProps->refcount++;
        return;
    }
    WriteLog("****************** %s ******************\n", g_szZonesCfg);
    char path[MAX_PATH];
    GetCurrentDirectoryA(MAX_PATH, path);
    strcat(path, "\\");
    strcat(path, g_szZonesCfg);
    CIniFile ini(path, false);
    sObject *objects = owner ? *(sObject **)(owner + 0xB4) : 0;
    char key[8], name[64];
    int n = -1;
    do {
        n++;
        sprintf(key, "%d", n);
        ini.GetPrivateProfileString("Zones List", key, "", name, 63);
    } while (strlen(name));
    int def = ini.GetPrivateProfileInt("Zones List", "Default", 0);
    if (!n)
        return;
    g_pZonesProps = new CZonesProps(n, def);
    m_pProps = g_pZonesProps;
    m_pProps->refcount++;
    SZoneEffect e;
    e.m_fScale = 1.0f;
    char buf[64], text[64];
    for (int i = 0; i < m_pProps->m_nTypes; i++) {
        char *tname = m_pProps->m_pTypeNames[i];
        sprintf(buf, "%d", i);
        ini.GetPrivateProfileString("Zones List", buf, "", tname, 63);
        CZoneType *t = &m_pProps->m_pTypes[i];
        ini.GetPrivateProfileString(m_pProps->m_pTypeNames[i], "Category", "", buf, 63); ZONES_INI_NAME(buf);
        if (buf[0]) {
            for (int c = 0; c < 14; c++)
                if (!stricmp(buf, s_szCompartments[c])) {
                    t->m_nCategory = c;
                    break;
                }
            if (t->m_nCategory == -1)
                WriteLog("Invalid category: %s specified for zones %s\n", buf, m_pProps->m_pTypeNames[i]);
        }
        t->m_fMultiplier = ini.GetPrivateProfileFloat(m_pProps->m_pTypeNames[i], "Multiplier", t->m_fMultiplier);
        t->m_fFlotability = ini.GetPrivateProfileFloat(m_pProps->m_pTypeNames[i], "Flotability", t->m_fFlotability);
        STAB_DO(float ft = ini.GetPrivateProfileFloat(m_pProps->m_pTypeNames[i], "FloodingTime", 1.0f / t->m_fFloodRate); t->m_fFloodRate = ft != 0.0f ? 1.0f / ft : 3.402823466e+38F) STAB_ORIG(t->m_fFloodRate = 1.0f / ini.GetPrivateProfileFloat(m_pProps->m_pTypeNames[i], "FloodingTime", 1.0f / t->m_fFloodRate))   // COL-11: FloodingTime 0: FLT_MAX, not inf (no NaN)
        t->m_fCriticFlotation = ini.GetPrivateProfileFloat(m_pProps->m_pTypeNames[i], "Critic Flotation", t->m_fCriticFlotation);
        t->m_fExplodingTime = ini.GetPrivateProfileFloat(m_pProps->m_pTypeNames[i], "Exploding Time", t->m_fExplodingTime);
        t->m_fArmor = ini.GetPrivateProfileFloat(m_pProps->m_pTypeNames[i], "Armor Level", -1.0f);
        int hp = ini.GetPrivateProfileInt(m_pProps->m_pTypeNames[i], "HitPoints", 100);
        t->m_nHitPoints = hp;
        STAB_DO(t->m_fDamageFactor = hp ? 1.0f / hp : 3.402823466e+38F) STAB_ORIG(t->m_fDamageFactor = 1.0f / hp)   // COL-11: HitPoints 0: FLT_MAX, not inf (0 damage stays 0)
        t->m_bDestructible = ini.GetPrivateProfileYesNo(m_pProps->m_pTypeNames[i], "Destructible", false);
        t->m_bCritical = ini.GetPrivateProfileYesNo(m_pProps->m_pTypeNames[i], "Critical", false);
        if (t->m_bCritical)
            t->m_fCriticalChance = ini.GetPrivateProfileFloat(m_pProps->m_pTypeNames[i], "Critical Chance", 0);
        float depth = ini.GetPrivateProfileFloat(m_pProps->m_pTypeNames[i], "Crash Depth", -1.0f);
        t->m_fCrashDepth = depth;
        if (depth > 0.0f)
            t->m_fCrashDepth = depth * 0.1f;
        int cargo = m_pProps->FindCargo(ZONES_INI_NAME_COPY(ini.GetPrivateProfileStringPtr(m_pProps->m_pTypeNames[i], "CargoType", s_CargoTypes[t->m_nCargo].m_szName), text));   // (text: free until the effects below)
        if (cargo != -1)
            t->m_nCargo = cargo;
        int k = 0;
        do {
            k++;
            e.m_fLevel = 0;
            e.m_pEffect = 0;
            sprintf(buf, "Effect%d", k);
            ini.GetPrivateProfileString(m_pProps->m_pTypeNames[i], buf, "", text, 63);
            if (!strlen(text))
                break;
            char *comma = strchr(text, ',');
            if (!comma)
                WriteLog("The Zone %s has invalid effect description %s. There is no coma delimitating the damage percent. Default 0 value will be used!\n",
                    m_pProps->m_pTypeNames[i], buf);
            else {
                *comma = 0;
                e.m_fLevel = atoi(comma + 1) * 0.01f;
            }
            if (objects) {
                e.m_pEffect = utl::FindSubObjectByName(objects, text);
                if (!e.m_pEffect)
                    WriteLog("There is no object with the name %s specified in %s for zone type %s\n", text, buf, m_pProps->m_pTypeNames[i]);
                else
                    t->m_pEffects->push_back(e);
            }
            // up to 99 effects
        } while (strlen(text) && k < 100);

        t->m_nFather = ini.GetPrivateProfileInt(m_pProps->m_pTypeNames[i], "Father", -1);
        if (STAB_SEL(t->m_nFather > m_pProps->m_nTypes - 1 || t->m_nFather < -1, t->m_nFather > m_pProps->m_nTypes - 1)) {   // COL-11: Father < -1 too
            WriteLog("The zone type %s has invalid father\n", m_pProps->m_pTypeNames[i]);
            t->m_nFather = -1;
        }
    }
    m_pProps->m_fExplosionRange = ini.GetPrivateProfileFloat("Global Params", "CargoExplosionRange", m_pProps->m_fExplosionRange * 10.0f) * 0.1f;
    for (int c = 1; c < m_pProps->m_nCargo; c++) {
        sprintf(buf, "%sExplosion", m_pProps->m_pCargo[c].m_szName);
        ini.GetPrivateProfileString("Global Params", buf, "#Splinter_explosion", text, 63);
        m_pProps->m_pCargo[c].m_pExplosion = objects ? utl::FindSubObjectByName(objects, text) : 0;
        if (!m_pProps->m_pCargo[c].m_pExplosion)
            WriteLog("There is no explosion effect associated with %s. %s was specified but not found", m_pProps->m_pCargo[c].m_szName, text);
        // A3-COL-02: the original formats this key with the float factor instead of the name
        // (0x10011ca9 fld [eax+esi+0x14] / fstp qword / push "%sForceMultiplyer"): %s takes the low
        // dword of (double)2.0 / 1.0 = NULL and msvcr71 prints "(null)", so the key it reads is
        // "(null)ForceMultiplyer" for every cargo type.  No Zones.cfg has it: the built-in factors
        // (Ammo 2, Fuel 1, Custom 1) always stay, and <cargo>ForceMultiplyer is never honoured
        // (stock has Ammo 4.0 / Fuel 0.5, GWX 1.5 / 0.5).  The literal key is that behaviour
        // without the undefined sprintf.  FixZonesForceMultiplier (category B, default 0) reads the
        // key the file really has.
        if (STAB_FIX(FixZonesForceMultiplier))
            sprintf(buf, "%sForceMultiplyer", m_pProps->m_pCargo[c].m_szName);
        else
            strcpy(buf, "(null)ForceMultiplyer");
        m_pProps->m_pCargo[c].m_fFactor = ini.GetPrivateProfileFloat("Global Params", buf, m_pProps->m_pCargo[c].m_fFactor);
    }
    sAmmoDamageInfo::s_fVariation = ini.GetPrivateProfileFloat("Global Params", "Penetration Threshold", 0.2f);
    sAmmoDamageInfo::s_fArmorFactor = ini.GetPrivateProfileFloat("Global Params", "Armor Level Factor", 4.0f);
    m_pProps->m_fCollisionFactor = ini.GetPrivateProfileFloat("Global Params", "Collision Factor", m_pProps->m_fCollisionFactor);
}

// In-class, compiler-generated and STL members (bound by sh3match):
// FUNCTION: SH3COLLISIONS 0x100107a0
// CZonesPropsData::GetClassID
// FUNCTION: SH3COLLISIONS 0x100107c0
// CZonesPropsData::Sweep
// FUNCTION: SH3COLLISIONS 0x100107e0
// std::copy
// FUNCTION: SH3COLLISIONS 0x10010820
// std::copy_backward
// FUNCTION: SH3COLLISIONS 0x10010860
// ??_GIZonesSweep
// FUNCTION: SH3COLLISIONS 0x10010910
// ??_ECZonesPropsData adjustor thunk
// FUNCTION: SH3COLLISIONS 0x10010920
// std::vector::_Xlen
// FUNCTION: SH3COLLISIONS 0x10010970
// CZonesPropsData::Clone
// FUNCTION: SH3COLLISIONS 0x100109c0
// ??_GCZonesProps
// FUNCTION: SH3COLLISIONS 0x10010a20
// ??_GCZonesPropsData
// FUNCTION: SH3COLLISIONS 0x10010a80
// std::_Construct
// FUNCTION: SH3COLLISIONS 0x10010aa0
// std::_Uninit_copy
// FUNCTION: SH3COLLISIONS 0x10010b10
// std::_Uninit_fill_n
// FUNCTION: SH3COLLISIONS 0x10011060
// std::vector::_Ucopy
// FUNCTION: SH3COLLISIONS 0x10011080
// std::vector::_Ufill
// FUNCTION: SH3COLLISIONS 0x100110b0
// std::vector::_Insert_n
// FUNCTION: SH3COLLISIONS 0x10011370
// std::vector::insert
// FUNCTION: SH3COLLISIONS 0x100113e0
// std::vector::push_back
// FUNCTION: SH3COLLISIONS 0x10011460
// CZoneType::CZoneType
// FUNCTION: SH3COLLISIONS 0x10011d90
// CZonesPropsClass::CreateInstance
// FUNCTION: SH3COLLISIONS 0x10011dc0
// ??_ECZoneType
