// SH3ColManager.h - the "SH3ColManager" controller (SH3ColManager.cpp): the scene's collision manager, on the
// game's scene root (CGameSim::m_818).  Its queries (slots 14-17) are used by Explossive, DamageEffects and
// TerrainCollider; MSG_GET_COLMGR returns its hit listener registry (IHitListeners).  Our file name.
#ifndef SH3COL_SH3COLMANAGER_H
#define SH3COL_SH3COLMANAGER_H
#include "../Kernel/Kernel.h"
#include "../Kernel/RayTracing.h"   // sRayTracingParams
#include "ColisionableObject.h"     // CHitListeners, SRayHit, STerrainHit

#define COLMANAGER_CLASSID  0x36261551
#define MSG_GET_COLMGR      0x095BC8D4      // our name: returns the hit listener registry (IHitListeners *)

// One instance lives on the game's scene root (sh3.exe creates it): each tick it runs the
// grounding and ship-ship collision pass over all ColisionableObjects, and it offers the queries
// the weapons code uses (RayCollide for shells/torpedoes, TerrainCollide, Explode).
class SH3ColManager : public sController
{
public:
    CHitListeners    *m_pListeners;     // +0x40
    sObject          *m_pOwner;         // +0x44

    SH3ColManager(sRuntimeInstance **list, sObject *owner);
    SH3ColManager(SH3ColManager &other) : sController(other) { m_pListeners = 0; }
    __forceinline virtual ~SH3ColManager() { delete m_pListeners; }     // FITTED: __forceinline
    virtual unsigned int GetClassID() { return COLMANAGER_CLASSID; }
    virtual bool IsKindOf(unsigned int id);
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *Clone() { return new SH3ColManager(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual SRayHit *RayCollide(float *from, float *to, float radius, void *source);      // 14
    virtual STerrainHit *TerrainCollide(float *p, float radius, sRayTracingParams *ray); // 15
    virtual void Explode(float *p, float radius, sRuntimeInstance *ammo, SRayHit *hit);  // 16
    virtual sAutoList *GetStaticObjects();      // 17
};

#endif // SH3COL_SH3COLMANAGER_H
