// ShipDamageState.h - CShipDamageState, the "ShipDamageState" controller (ShipDamageState.cpp has its
// functions and the evidence for them).  Its own header since the cleanup C11, for CPCollisions.cpp, which reads
// the player's ColisionableObject through it: EffectManagers' CInteriorSMProxy::Action (1.4b 0x10003a90)
// creates the "ShipDamageState" in the controller list of the player submarine's first sSector ancestor
// (IsKindOf(9); Kernel 0x10002670 sSector::GetClassID returns 9), at the list's head (sAutoList::Link), and
// its Action stores the submarine's ColisionableObject at +0x4C (FindCtl 0x3420F55B; SetHitPoints 0x10011e90
// reads it there).
#ifndef SH3COLLISIONS_SHIPDAMAGESTATE_H
#define SH3COLLISIONS_SHIPDAMAGESTATE_H
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/TRuntime.h"
#include <map>
#include "ColisionableObject.h"   // IExplosive, IHitListeners, ColisionableObject
#include "SH3ZonesCtrl.h"         // CZonesCtrl

#define SHIPDAMAGESTATE_CLASSID 0x91CCD685

class CShipDamageState : public TRuntime<CShipDamageState, SHIPDAMAGESTATE_CLASSID, sController, CRuntimeProps>,
                         public IExplosive
{
public:
    typedef TRuntime<CShipDamageState, SHIPDAMAGESTATE_CLASSID, sController, CRuntimeProps> Base;
    typedef std::multimap<int, int> ZoneMap;

    ColisionableObject *m_pColObject;   // +0x4C
    CZonesCtrl     *m_pZones;       // +0x50
    int             m_nHitPoints;   // +0x54  hit-point threshold last reported (SetHitPoints)
    float           m_fCollision;   // +0x58  strongest collision of the current frame
    float           m_fHit;         // +0x5C  strongest hit level of the current frame
    ZoneMap         m_Zones;                    // +0x60  compartment -> zone index (cache, -1: compartment has no zone)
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

    virtual bool OnHit(SRayHit *hit);
    virtual bool OnCollision(SColPair *pair);
    virtual bool OnImpact(STerrainHit *hit);   // COL-13 (stage 2): the original has no override (IExplosive's: false)
    void ReportCollision(float energy); // COL-13

    ZoneMap::iterator FindCompartment(int compartment);
};
ENG_ASSERT_OFFSET(CShipDamageState, m_pColObject, 0x4c);

#endif // SH3COLLISIONS_SHIPDAMAGESTATE_H
