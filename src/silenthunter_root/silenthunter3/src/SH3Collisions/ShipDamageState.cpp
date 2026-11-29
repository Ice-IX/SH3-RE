// ShipDamageState.cpp - the "ShipDamageState" controller (SH3Collisions.act, 0x10011e90-0x10012e9f;
// the image has no __FILE__ strings, so the file name is a reconstruction).  It keeps the damage
// state of the submarine for the interior state machine: the hit and collision levels of the last
// frame (IExplosive hooks, registered with the collision controller's manager), the flooding and
// damage of the zones (compartments) of the SH3ZonesCtrl user data.  The class is attested by the
// export ?rtClass@?$TRuntime@VCShipDamageState@@$0?GODDCJHL@UsController@@VCRuntimeProps@@@@2V...
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/TRuntime.h"
#include "../Utils/Utils.h"
#include <map>
#include "../Stability/Stability.h"
#ifndef SH3_STL_PAD    // VC7.1: empty (VS2022: vs/shared/toolchain_check.h)
#define SH3_STL_PAD
#endif

STAB_SWITCH(FixAnyCompartmentFlooding, 1)
STAB_SWITCH(FixCollisionCrewReaction, 0)
#define SHIPDAMAGESTATE_CLASSID 0x91CCD685
#define COLOBJECT_CLASSID       0x3420F55B      // the "ColisionableObject" controller
#define ZONESCTRL_ID            0x1D477B17      // the SH3ZonesCtrl user data
#define MSG_GET_COLMGR          0x095BC8D4      // returns the hit listener registry   // FITTED name
#define GAMEROOT_CLASSID        0x775ABC28
#define COLMANAGER_CLASSID      0x36261551      // SH3ColManager.cpp (COL-13)

// The hit notifications of an explosive object (Explossive.cpp).
class IExplosive
{
public:
    virtual ~IExplosive() {}
    virtual bool OnHit(char *hit) { return false; }
    virtual bool OnCollision(char *hit) { return false; }
    virtual bool OnImpact(char *hit) { return false; }
};

// The registry of the hit listeners (ColisionableObject.h; vftable 0x10019ee4: [0] the deleting destructor,
// [1] Register 0x100046d0, [2] Unregister 0x10004620).   // FITTED names
class IHitListeners
{
public:
    virtual ~IHitListeners() {}
    virtual bool Register(IExplosive *l) = 0;
    virtual bool Unregister(IExplosive *l) = 0;
};
bool ColHitListenersAlive(void *reg);           // COL-12 (ColisionableObject.cpp)

// The ColisionableObject controller (ColisionableObject.cpp), as far as it is used here.  // FITTED names
struct CColObjectView : public sController
{
    char  _pad40[0xB4 - 0x40];
    float m_fHitPoints;             // +0xB4  "Hit_Points"
    float m_fDamage;                // +0xB8
};

// The properties of a zone (SH3ZonesCtrl.cpp).   // FITTED names
struct CZoneProps
{
    char  _pad00[0x2C];
    int   m_nCompartment;           // +0x2C
};

// A zone of SH3ZonesCtrl (0x68 bytes).   // FITTED names
class CZoneInfo
{
public:
    virtual CZoneProps *GetProps() = 0;
    char  _pad04[0x14 - 4];
    float m_fDamage;                // +0x14
    char  _pad18[0x1C - 0x18];
    float m_fFlooding;              // +0x1C
    char  _pad20[0x68 - 0x20];
};

// The SH3ZonesCtrl user data (SH3ZonesCtrl.cpp).
class CZonesData : public sRuntimeInstance
{
public:
    virtual void _v9() = 0;
    virtual void _v10() = 0;
    virtual int GetZoneCount() = 0;              // slot 11
    char       _pad18[0x38 - 0x18];
    CZoneInfo *m_pZones;                         // +0x38
};

// The global zones properties (SH3ZonesProps.cpp).
class CZonesProps
{
public:
    virtual void _v0() = 0; virtual void _v1() = 0; virtual void _v2() = 0; virtual void _v3() = 0;
    virtual void _v4() = 0; virtual void _v5() = 0; virtual void _v6() = 0; virtual void _v7() = 0;
    virtual void _v8() = 0; virtual void _v9() = 0; virtual void _v10() = 0; virtual void _v11() = 0;
    virtual int GetCompartment(char *name) = 0;  // slot 12
};
extern CZonesProps *g_pZonesProps;              // SH3ZonesProps.cpp (.bss 0x10020680)

struct sHitInfo                                 // FITTED
{
    char  _pad00[0x40];
    float m_fDamage;                // +0x40
    float m_fExtra;                 // +0x44
    char  _pad48[0x4C - 0x48];
    float m_fLevel;                 // +0x4C
};

class CShipDamageState : public TRuntime<CShipDamageState, SHIPDAMAGESTATE_CLASSID, sController, CRuntimeProps>,
                         public IExplosive
{
public:
    typedef TRuntime<CShipDamageState, SHIPDAMAGESTATE_CLASSID, sController, CRuntimeProps> Base;
    typedef std::multimap<int, int> ZoneMap;

    CColObjectView *m_pColObject;   // +0x4C
    CZonesData     *m_pZones;       // +0x50
    int             m_nHitPoints;   // +0x54  hit-point threshold last reported (SetHitPoints)
    float           m_fCollision;   // +0x58  strongest collision of the current frame
    float           m_fHit;         // +0x5C  strongest hit level of the current frame
    ZoneMap         m_Zones; SH3_STL_PAD        // +0x60  compartment -> zone index (cache, -1: compartment has no zone)
    IHitListeners  *m_pRegistry;    // COL-12: where Action registered this (0: not registered)
    IHitListeners  *m_pMgrRegistry; // COL-13 (FixCollisionCrewReaction): SH3ColManager's listeners (ship pairs)
    float           m_fCollCool;    // COL-13: seconds until the next collision may be reported

    CShipDamageState(sRuntimeInstance **list, sObject *owner);
    CShipDamageState(CShipDamageState &other);
    virtual ~CShipDamageState();    // COL-12
    // The virtual queries below are the interface the interior state machine (crew/compartment
    // animations and sounds) uses: "did we just collide", "was the last hit stronger than x",
    // "is compartment <name> flooding / damaged".
    virtual void Action(float dt);
    virtual bool SetHitPoints(int hp);
    virtual bool HasFlooding();
    virtual bool HasFloodIn(char *compartment);
    virtual bool HasDamageOn(char *compartment);
    virtual int  HasCollision();
    virtual int  HitAbove(float level);

    virtual bool OnHit(char *hit);
    virtual bool OnCollision(char *hit);
    virtual bool OnImpact(char *hit);   // COL-13 (stage 2): the original has no override (IExplosive's: false)
    void ReportCollision(float energy); // COL-13

    ZoneMap::iterator FindCompartment(int compartment);
};

// True once each time the hull's remaining hit points drop below a new threshold `hp` (and only
// while the damage taken is still below it).
// FUNCTION: SH3COLLISIONS 0x10011e90
bool CShipDamageState::SetHitPoints(int hp)
{
    if (m_pColObject && hp < m_nHitPoints && hp >= m_pColObject->m_fDamage) {
        m_nHitPoints = hp;
        return true;
    }
    return false;
}

// Any zone flooding?  Note the inverted null test, as in the original: with zones present it
// always answers false (and without zones it would dereference null).
// FUNCTION: SH3COLLISIONS 0x10011ec0
bool CShipDamageState::HasFlooding()
{
    // COL-14 (B, FixAnyCompartmentFlooding): the null test the right way round; the original returns false
    // whenever there are zones (and dereferences null without them)
    if (STAB_FIX(FixAnyCompartmentFlooding)) {
        if (!m_pZones || !m_pZones->m_pZones)
            return false;
        for (int i = 0; i < m_pZones->GetZoneCount(); i++)
            if (m_pZones->m_pZones[i].m_fFlooding > 0.0f)
                return true;
        return false;
    }
    if (m_pZones)
        return false;
    STAB_RETV(true, false)  // COL-14 (A part): no zones, the loop would dereference null
    for (int i = 0; i < m_pZones->GetZoneCount(); i++)
        if (m_pZones->m_pZones[i].m_fFlooding > 0.0f)
            return true;
    return false;
}

// FUNCTION: SH3COLLISIONS 0x10011f10
int CShipDamageState::HasCollision()
{
    return m_fCollision != 0.0f;
}

// FUNCTION: SH3COLLISIONS 0x10011f30
int CShipDamageState::HitAbove(float level)
{
    return m_fHit > level;
}

// First tick: finds the ColisionableObject controller (hit points) and the zones user data, and
// registers for hit notifications.  Every tick: clears the per-frame hit/collision levels (the
// notifications of the next frame fill them again).
// FUNCTION: SH3COLLISIONS 0x10012130
void CShipDamageState::Action(float dt)
{
    if (!m_bFlag) {
        if (m_pOwner && !m_pOwner->IsKindOf(GAMEROOT_CLASSID))
            m_pOwner = 0;
        sObject *obj = (sObject *)target;
        if (obj) {
            m_pColObject = (CColObjectView *)utl::FindCtl(obj, COLOBJECT_CLASSID, false);
            if (m_pColObject)
                m_nHitPoints = (int)m_pColObject->m_fHitPoints;
            else
                Trace("ERROR: No collision controller on %s. The damage state won't work!", obj->name);
            m_pZones = (CZonesData *)obj->subObjects->FindByID(0, ZONESCTRL_ID, 0);
            if (!m_pZones)
                Trace("ERROR: No zones information on %s. The damage state won't work!", obj->name);
            if (m_pColObject) {
                IHitListeners *mgr = (IHitListeners *)m_pColObject->Message(MSG_GET_COLMGR, 0, 0);
                if (mgr) {
                    mgr->Register(this);
                    m_pRegistry = mgr;      // COL-12
                }
            }
            // COL-13 (B, FixCollisionCrewReaction): also listen to the scene's SH3ColManager, the only sender of
            // the ship-against-ship OnCollision (the ColisionableObject's own list gets OnHit and, for groundings,
            // OnImpact).  The original never joins it, so the interior's "on collision" reactions never fire.
            if (STAB_FIX(FixCollisionCrewReaction) && m_pColObject) {
                sObject *root = obj;
                while (root->parent)
                    root = root->parent;
                sRuntimeInstance *cm = root->subObjects ? root->subObjects->FindByID(0, COLMANAGER_CLASSID, 0) : 0;
                IHitListeners *reg = cm ? (IHitListeners *)cm->Message(MSG_GET_COLMGR, 0, 0) : 0;
                if (reg && reg != m_pRegistry) {
                    reg->Register(this);
                    m_pMgrRegistry = reg;
                }
            }
        }
        m_bFlag = true;
    }
    if (m_fCollCool > 0.0f)     // COL-13
        m_fCollCool -= dt;
    m_fHit = 0;
    m_fCollision = 0;
}

// The zones of a compartment id (as defined in SH3ZonesProps), built lazily into the multimap.
// FUNCTION: SH3COLLISIONS 0x10012a00
CShipDamageState::ZoneMap::iterator CShipDamageState::FindCompartment(int compartment)
{
    ZoneMap::iterator it = m_Zones.find(compartment);
    if (it == m_Zones.end()) {
        bool found = false;
        for (int i = 0; i < m_pZones->GetZoneCount(); i++) {
            if (m_pZones->m_pZones[i].GetProps()->m_nCompartment == compartment) {
                m_Zones.insert(ZoneMap::value_type(compartment, i));
                found = true;
            }
        }
        if (!found) {
            m_Zones.insert(ZoneMap::value_type(compartment, -1));
            compartment = -1;
        }
        return m_Zones.find(compartment);
    }
    return it;
}

// FUNCTION: SH3COLLISIONS 0x10012b20
bool CShipDamageState::HasFloodIn(char *compartment)
{
    if (!g_pZonesProps || !compartment || !m_pZones)
        return false;
    int id = g_pZonesProps->GetCompartment(compartment);
    STAB_DO(if (id == -1) { Trace("ERORR: Invalid compartiment name %s specified in HasFloodIn", compartment); return false; }) ZoneMap::iterator it = FindCompartment(id);   // COL-15: an unknown name, not the uncategorised zones
    if (it == m_Zones.end()) {
        Trace("ERORR: Invalid compartiment name %s specified in HasFloodIn", compartment);
        return false;
    }
    if (it->second < 0)
        return false;
    do {
        if (m_pZones->m_pZones[it->second].m_fFlooding > 0.0f)
            return true;
        ++it;
        if (it == m_Zones.end())
            return false;
    } while (it->first != id);
    return false;
}

// FUNCTION: SH3COLLISIONS 0x10012be0
bool CShipDamageState::HasDamageOn(char *compartment)
{
    if (!g_pZonesProps || !compartment || !m_pZones)
        return false;
    int id = g_pZonesProps->GetCompartment(compartment);
    STAB_DO(if (id == -1) { Trace("ERORR: Invalid compartiment name %s specified in HasDamageOn", compartment); return false; }) ZoneMap::iterator it = FindCompartment(id);   // COL-15
    if (it == m_Zones.end()) {
        Trace("ERORR: Invalid compartiment name %s specified in HasDamageOn", compartment);
        return false;
    }
    if (it->second < 0)
        return false;
    do {
        if (m_pZones->m_pZones[it->second].m_fDamage > 0.0f)
            return true;
        ++it;
        if (it == m_Zones.end())
            return false;
    } while (it->first != id);
    return false;
}

// FUNCTION: SH3COLLISIONS 0x10012ca0
CShipDamageState::CShipDamageState(sRuntimeInstance **list, sObject *owner) : Base(list, owner)
{
    m_pColObject = 0; m_pZones = 0; m_fCollision = 0; m_fHit = 0; m_nHitPoints = -1;
    m_pRegistry = 0;    // COL-12
    m_pMgrRegistry = 0; m_fCollCool = 0;    // COL-13
}

// COL-12: the original has no destructor, so a ShipDamageState deleted while its ColisionableObject lives on
// stays in the hit listeners and the next hit calls OnHit through freed memory.  Unregister when the registry
// still exists (ColHitListenersAlive: in the normal unload the ColisionableObject, with its registry, is gone
// first, and nothing is done).
CShipDamageState::~CShipDamageState()
{
    if (StabOn() && m_pRegistry && ColHitListenersAlive(m_pRegistry))
        m_pRegistry->Unregister(this);
    if (m_pMgrRegistry && ColHitListenersAlive(m_pMgrRegistry))     // COL-13 (registered only with the fixes on)
        m_pMgrRegistry->Unregister(this);
}

// FUNCTION: SH3COLLISIONS 0x10012d10
bool CShipDamageState::OnHit(char *hit)
{
    m_fHit = m_fHit > ((sHitInfo *)hit)->m_fLevel ? m_fHit : ((sHitInfo *)hit)->m_fLevel;
    return false;
}

// FUNCTION: SH3COLLISIONS 0x10012d40
bool CShipDamageState::OnCollision(char *hit)
{
    if (STAB_FIX(FixCollisionCrewReaction)) {
        // COL-13: SH3ColManager reports every ship pair of the scene (SColPair: A +0x00, B +0x04, the energies
        // lost at +0x40 / +0x44): only the pairs with our own boat count
        void *a = *(void **)hit, *b = *(void **)(hit + 4);
        if (m_pColObject && (a == (void *)m_pColObject || b == (void *)m_pColObject))
            ReportCollision(((sHitInfo *)hit)->m_fExtra + ((sHitInfo *)hit)->m_fDamage);
        return false;
    }
    float v = ((sHitInfo *)hit)->m_fExtra + ((sHitInfo *)hit)->m_fDamage;
    m_fCollision = !(v < m_fCollision) ? v : m_fCollision;
    return false;
}

// COL-13 (B, FixCollisionCrewReaction): a grounding (or a static object) of our own boat.  The STerrainHit of
// SH3ColManager (energy lost at +0x2C, the ColisionableObject at +0x34) arrives twice: from the manager's list
// (every ship) and from our ColisionableObject's NotifyImpact (only damaging impacts); both are filtered.
bool CShipDamageState::OnImpact(char *hit)
{
    if (!STAB_FIX(FixCollisionCrewReaction))
        return false;
    if (m_pColObject && *(void **)(hit + 0x34) == (void *)m_pColObject)
        ReportCollision(*(float *)(hit + 0x2C));
    return false;
}

// COL-13: the energy filter of the fixed reactions.  The original's "any contact energy this frame" would
// restart the crew's stumble animation every frame while the boat scrapes along a hull or rests on the sea
// bed, so a contact counts only above the energy at which SH3CollisionEffects raises its dust effect
// (10 x energy > 1e5), and at most once every 3 seconds.
void CShipDamageState::ReportCollision(float energy)
{
    if (!(energy * 10.0f > 100000.0f) || m_fCollCool > 0.0f)
        return;
    m_fCollision = energy > m_fCollision ? energy : m_fCollision;
    m_fCollCool = 3.0f;
}

// FUNCTION: SH3COLLISIONS 0x10012dc0
CShipDamageState::CShipDamageState(CShipDamageState &other) : Base(other)
{
    m_pColObject = 0; m_pZones = 0; m_fCollision = 0; m_fHit = 0; m_nHitPoints = -1;
    m_pRegistry = 0;    // COL-12: the clone registers with its own object in its first Action
    m_pMgrRegistry = 0; m_fCollCool = 0;    // COL-13
}

template <>
inline CShipDamageState::Base::RuntimeClass::RuntimeClass()
{
    ExportClass("ShipDamageState", "Maintain the damage state of the sub for interior state machine", (RuntimeCategory)1000, 0);
}
template <> CShipDamageState::Base::RuntimeClass CShipDamageState::Base::rtClass;
#if _MSC_VER >= 1900    // C++: without an initializer the line above only declares it (VC7.1 defined it)
template <> CShipDamageState::Base::RuntimeClass CShipDamageState::Base::rtClass{};
#endif

// In-class, template and STL members (bound by sh3match):
// FUNCTION: SH3COLLISIONS 0x10011f50
// TRuntime::IsKindOf
// FUNCTION: SH3COLLISIONS 0x10011f80
// TRuntime::GetRuntimeClass
// FUNCTION: SH3COLLISIONS 0x10011f90
// TRuntime::GetClassID
// FUNCTION: SH3COLLISIONS 0x10011fa0
// _Tree::_Lrotate
// FUNCTION: SH3COLLISIONS 0x10012000
// _Tree::_Rrotate
// FUNCTION: SH3COLLISIONS 0x10012060
// _Tree::_Max
// FUNCTION: SH3COLLISIONS 0x10012080
// _Tree::_Min
// FUNCTION: SH3COLLISIONS 0x100120a0
// _Tree_nod::_Node::_Node
// FUNCTION: SH3COLLISIONS 0x100120e0
// ??_Gout_of_range
// FUNCTION: SH3COLLISIONS 0x10012110
// ??_GRuntimeClass
// FUNCTION: SH3COLLISIONS 0x10012200
// _Tree::const_iterator::_Inc
// FUNCTION: SH3COLLISIONS 0x10012260
// _Tree::_Buynode(l, p, r, val, color)
// FUNCTION: SH3COLLISIONS 0x10012300
// _Tree::_Erase
// FUNCTION: SH3COLLISIONS 0x10012350
// _Tree::find
// FUNCTION: SH3COLLISIONS 0x100123c0
// _Tree::_Insert
// FUNCTION: SH3COLLISIONS 0x10012550
// _Tree::erase(iterator)
// FUNCTION: SH3COLLISIONS 0x10012820
// _Tree::_Buynode()
// FUNCTION: SH3COLLISIONS 0x100128d0
// _Tree::insert
// FUNCTION: SH3COLLISIONS 0x10012940
// _Tree::erase(first, last)
// FUNCTION: SH3COLLISIONS 0x10012af0
// _Tree::_Tidy
// FUNCTION: SH3COLLISIONS 0x10012d70
// IExplosive ??_E adjustor thunk
// FUNCTION: SH3COLLISIONS 0x10012d80
// ??_GCShipDamageState
// FUNCTION: SH3COLLISIONS 0x10012e40
// TRuntime::Clone
// FUNCTION: SH3COLLISIONS 0x10012e70
// TRuntime::RuntimeClass::CreateInstance
// FUNCTION: SH3COLLISIONS 0x100127f0
// std::out_of_range/length_error copy constructor (ICF)
