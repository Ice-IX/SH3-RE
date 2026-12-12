// SH3ZonesProps.h - the zone properties of Data\Zones.cfg (SH3Collisions; defined in SH3ZonesProps.cpp):
// the zone types, the cargo types, the global CZonesProps (g_pZonesProps) and its user data instance
// CZonesPropsData (class 0x346F3CD1, on the game's scene root; SH3Sim's Hydro reads its zone types).
// Our names; the Zones.cfg keys are attested.
#ifndef SH3COL_SH3ZONESPROPS_H
#define SH3COL_SH3ZONESPROPS_H
#include <vector>
#include "../Kernel/Kernel.h"

#define ZONESPROPS_CLASSID  0x346F3CD1
#define MSG_ZP_GETPROPS     7000            // our names
#define MSG_ZP_SAVE         7001
#define MSG_ZP_COUNT        7002
#define MSG_ZP_GETTYPE      7003
#define MSG_ZP_GETSWEEP     0x249855BF

struct CZoneState;
typedef int (*ZoneFn)(sObject *obj, CZoneState *zone, void *ctx);
sObject *SweepZones(sObject *obj, ZoneFn fn, void *ctx);      // SH3ZonesCtrl.cpp

// A cargo type: the explosion of a zone filled with it is multiplied by m_fFactor.  // our names
struct SCargoType
{
    int   m_nID;
    char  m_szName[12];
    sObject *m_pExplosion;          // +0x10  "<name>Explosion" of Global Params
    float m_fFactor;                // +0x14  "<name>ForceMultiplyer"
};

// An explosion effect of a zone type ("Effect%d" = "name, chance").   // FITTED
struct SZoneEffect
{
    float    m_fLevel;              // the damage level from which the effect shows
    float    m_fScale;
    sObject *m_pEffect;
};

// A zone type of Data\Zones.cfg (0x44 bytes).   // our names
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

// The global zone properties (g_pZonesProps).   // our names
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

extern CZonesProps *g_pZonesProps;                  // 0x10020680 (SH3ZonesProps.cpp)

// The zone sweep of the SH3ZonesProps instance (Message MSG_ZP_GETSWEEP).   // our names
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

#endif // SH3COL_SH3ZONESPROPS_H
