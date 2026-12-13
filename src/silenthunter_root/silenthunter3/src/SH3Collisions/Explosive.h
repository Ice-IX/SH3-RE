// Explosive.h -- the hit notifications of an explosive object (as in Explossive.cpp) and their registry: the
// interfaces SH3Collisions' collision manager (SH3ColManager, MSG_GET_COLMGR 0x095BC8D4) calls.  Listeners: EnvSim's
// VisualDamageManager, sh3.exe's CGameInfo (its second base) and CPageEffects.  Our file name.
#ifndef SH3COLLISIONS_EXPLOSIVE_H
#define SH3COLLISIONS_EXPLOSIVE_H

struct SRayHit;                     // RayHit.h: a projectile hit
struct SColPair;                    // ColisionableObject.h: a ship-ship collision
struct STerrainHit;                 // ColisionableObject.h: an impact on the terrain or a static object
class IExplosive
{
public:
    virtual ~IExplosive() {}
    virtual bool OnHit(SRayHit *hit) { return false; }
    virtual bool OnCollision(SColPair *pair) { return false; }
    virtual bool OnImpact(STerrainHit *hit) { return false; }
};

// The registry of the hit listeners (SH3ColManager's MSG_GET_COLMGR; vftable 0x10019630).
class IHitListeners
{
public:
    virtual ~IHitListeners() {}
    virtual bool Register(IExplosive *l) = 0;
    virtual bool Unregister(IExplosive *l) = 0;
};

#endif
