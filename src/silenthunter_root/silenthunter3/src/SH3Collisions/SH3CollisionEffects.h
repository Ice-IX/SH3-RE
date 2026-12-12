// SH3CollisionEffects.h - the "SH3CollisionEffects" sub-object (SH3CollisionEffects.cpp): the hit listener of
// the scene's collision manager that turns ship collisions and groundings into damage and effects.  Its
// m_pObject is the scene root it was created on (CGameSim); CPCollisions.cpp reads it.  Our file name.
#ifndef SH3COL_SH3COLLISIONEFFECTS_H
#define SH3COL_SH3COLLISIONEFFECTS_H
#include "../Kernel/Kernel.h"
#include "ColisionableObject.h"     // IExplosive, SRayHit, SColPair, STerrainHit

#define SH3COLLISIONEFFECTS_CLASSID 0x3881EB39

class SH3CollisionEffects : public sRuntimeInstance, public IExplosive
{
public:
    sAutoPointer m_pObject;         // +0x1C

    SH3CollisionEffects(sRuntimeInstance **list, sObject *obj);
    SH3CollisionEffects(SH3CollisionEffects &other);
    virtual ~SH3CollisionEffects();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeInstance *Clone();
    virtual sRuntimeClass *GetRuntimeClass();
    virtual bool OnHit(SRayHit *hit);
    virtual bool OnCollision(SColPair *pair);
    virtual bool OnImpact(STerrainHit *hit);
};

#endif // SH3COL_SH3COLLISIONEFFECTS_H
